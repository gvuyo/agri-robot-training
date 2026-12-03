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


// ===== Day 4: Complete Frame Tests =====

#include "protocol_payload.hpp"

TEST(ProtocolFrame, EncodesHeartbeatFrame) {
    Header header;
    header.type = MessageType::HEARTBEAT;
    header.payload_length = 0;
    header.sequence = 1;
    header.timestamp_ns = 1000;

    const auto payload = encode_heartbeat_payload();
    const auto frame = encode_frame(header, payload);

    const std::vector<uint8_t> expected = {
        0xA6, 0x31, 0x01, 0x01,
        0x00, 0x00,
        0x00, 0x00, 0x00, 0x01,
        0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x03, 0xE8
    };

    EXPECT_EQ(frame.size(), 18);
    EXPECT_EQ(frame, expected);
}

TEST(ProtocolFrame, EncodesTractorStateFrame) {
    Header header;
    header.type = MessageType::TRACTOR_STATE;
    header.payload_length = 24;
    header.sequence = 2;
    header.timestamp_ns = 1000;

    TractorStatePayload state;
    state.tractor_id = "TRACTOR-01";
    state.speed_mps = 12.34;
    state.heading_deg = 90.5;
    state.engine_rpm = 2500;
    state.pto_rpm = 540;

    const auto payload = encode_tractor_state_payload(state);
    const auto frame = encode_frame(header, payload);

    const std::vector<uint8_t> expected = {
        // Header: 18 bytes
        0xA6, 0x31, 0x01, 0x02,
        0x00, 0x18,
        0x00, 0x00, 0x00, 0x02,
        0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x03, 0xE8,

        // Payload: 24 bytes
        0x54, 0x52, 0x41, 0x43,
        0x54, 0x4F, 0x52, 0x2D,
        0x30, 0x31, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00,
        0x04, 0xD2,
        0x03, 0x89,
        0x09, 0xC4,
        0x02, 0x1C
    };

    EXPECT_EQ(frame.size(), 42);
    EXPECT_EQ(frame, expected);
}

TEST(ProtocolFrame, EncodesCommandFrame) {
    Header header;
    header.type = MessageType::COMMAND;
    header.payload_length = 4;
    header.sequence = 3;
    header.timestamp_ns = 1000;

    CommandPayload command;
    command.command_id = CommandId::SET_MODE;
    command.parameter = 1;

    const auto payload = encode_command_payload(command);
    const auto frame = encode_frame(header, payload);

    const std::vector<uint8_t> expected = {
        // Header: 18 bytes
        0xA6, 0x31, 0x01, 0x03,
        0x00, 0x04,
        0x00, 0x00, 0x00, 0x03,
        0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x03, 0xE8,

        // Payload: SET_MODE, AUTO
        0x01, 0x00, 0x00, 0x01
    };

    EXPECT_EQ(frame.size(), 22);
    EXPECT_EQ(frame, expected);
}

TEST(ProtocolFrame, DecodesHeartbeatFrame) {
    Header header;
    header.type = MessageType::HEARTBEAT;
    header.payload_length = 0;

    const auto frame = encode_frame(
        header,
        encode_heartbeat_payload()
    );

    const auto decoded = decode_frame(frame);

    ASSERT_TRUE(decoded.ok());
    EXPECT_EQ(decoded.frame.header.type, MessageType::HEARTBEAT);
    EXPECT_TRUE(decoded.frame.payload.empty());
}

TEST(ProtocolFrame, DecodesTractorStateFrame) {
    Header header;
    header.type = MessageType::TRACTOR_STATE;
    header.payload_length = 24;

    TractorStatePayload state;
    state.tractor_id = "TRACTOR-01";
    state.speed_mps = 12.34;
    state.heading_deg = 90.5;
    state.engine_rpm = 2500;
    state.pto_rpm = 540;

    const auto payload = encode_tractor_state_payload(state);
    const auto frame = encode_frame(header, payload);
    const auto decoded = decode_frame(frame);

    ASSERT_TRUE(decoded.ok());

    const auto decoded_state =
        decode_tractor_state_payload(decoded.frame.payload);

    ASSERT_TRUE(decoded_state.ok());
    EXPECT_EQ(decoded_state.value.tractor_id, "TRACTOR-01");
}

TEST(ProtocolFrame, RejectsTruncatedHeader) {
    std::vector<uint8_t> frame(17, 0);

    const auto decoded = decode_frame(frame);

    EXPECT_EQ(decoded.error, ProtocolError::TRUNCATED_HEADER);
}

TEST(ProtocolFrame, RejectsTruncatedPayload) {
    Header header;
    header.type = MessageType::TRACTOR_STATE;
    header.payload_length = 24;

    auto frame = encode_header(header);
    frame.push_back(0x01);

    const auto decoded = decode_frame(frame);

    EXPECT_EQ(decoded.error, ProtocolError::TRUNCATED_PAYLOAD);
}

TEST(ProtocolFrame, RejectsExcessBytes) {
    Header header;
    header.type = MessageType::HEARTBEAT;
    header.payload_length = 0;

    auto frame = encode_header(header);
    frame.push_back(0xFF);

    const auto decoded = decode_frame(frame);

    EXPECT_EQ(decoded.error, ProtocolError::EXCESS_BYTES);
}

TEST(ProtocolFrame, RejectsTypeLengthMismatch) {
    Header header;
    header.type = MessageType::HEARTBEAT;
    header.payload_length = 4;

    auto frame = encode_header(header);
    frame.insert(frame.end(), {0x01, 0x00, 0x00, 0x01});

    const auto decoded = decode_frame(frame);

    EXPECT_EQ(decoded.error, ProtocolError::TYPE_LENGTH_MISMATCH);
}

TEST(ProtocolFrame, RejectsInvalidCommandPayload) {
    Header header;
    header.type = MessageType::COMMAND;
    header.payload_length = 4;

    auto frame = encode_header(header);
    frame.insert(frame.end(), {0x01, 0x01, 0x00, 0x01});

    const auto decoded = decode_frame(frame);

    EXPECT_EQ(decoded.error, ProtocolError::INVALID_PAYLOAD);
}

TEST(ProtocolFrame, RejectsInvalidMagic) {
    Header header;
    header.type = MessageType::HEARTBEAT;
    header.payload_length = 0;

    auto frame = encode_header(header);
    frame[0] = 0x00;

    const auto decoded = decode_frame(frame);

    EXPECT_EQ(decoded.error, ProtocolError::INVALID_MAGIC);
}

TEST(ProtocolFrame, RejectsInvalidVersion) {
    Header header;
    header.type = MessageType::HEARTBEAT;
    header.payload_length = 0;

    auto frame = encode_header(header);
    frame[2] = 0x02;

    const auto decoded = decode_frame(frame);

    EXPECT_EQ(decoded.error, ProtocolError::INVALID_VERSION);
}

TEST(ProtocolFrame, RejectsUnknownType) {
    Header header;
    header.type = MessageType::HEARTBEAT;
    header.payload_length = 0;

    auto frame = encode_header(header);
    frame[3] = 0x99;

    const auto decoded = decode_frame(frame);

    EXPECT_EQ(decoded.error, ProtocolError::INVALID_TYPE);
}

// ===== Day 4: Additional Frame Validation Tests =====

TEST(ProtocolFrame, DecodesCommandFrame) {
    Header header;
    header.type = MessageType::COMMAND;
    header.payload_length = 4;
    header.sequence = 10;

    CommandPayload command;
    command.command_id = CommandId::SET_MODE;
    command.parameter = 1;

    const auto payload = encode_command_payload(command);
    const auto frame = encode_frame(header, payload);
    const auto decoded = decode_frame(frame);

    ASSERT_TRUE(decoded.ok());
    EXPECT_EQ(decoded.frame.header.type, MessageType::COMMAND);
    EXPECT_EQ(decoded.frame.payload, payload);

    const auto decoded_command =
        decode_command_payload(decoded.frame.payload);

    ASSERT_TRUE(decoded_command.ok());
    EXPECT_EQ(decoded_command.value.command_id, CommandId::SET_MODE);
    EXPECT_EQ(decoded_command.value.parameter, 1);
}

TEST(ProtocolFrame, RejectsOversizedPayload) {
    Header header;
    header.type = MessageType::HEARTBEAT;
    header.payload_length = 0;

    auto frame = encode_header(header);

    // 將 Header 的 payload_length 欄位改成 1025 (0x0401)
    frame[4] = 0x04;
    frame[5] = 0x01;

    const auto decoded = decode_frame(frame);

    EXPECT_FALSE(decoded.ok());
    EXPECT_EQ(decoded.error, ProtocolError::PAYLOAD_TOO_LARGE);
}

TEST(ProtocolFrame, RejectsEncodePayloadLengthMismatch) {
    Header header;
    header.type = MessageType::HEARTBEAT;
    header.payload_length = 1;

    const auto payload = encode_heartbeat_payload();

    EXPECT_ANY_THROW(encode_frame(header, payload));
}
