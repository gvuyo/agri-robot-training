#include "protocol_payload.hpp"

#include <gtest/gtest.h>

#include <stdexcept>

using namespace agri::protocol;

TEST(HeartbeatPayload, EncodesZeroBytes) {
    const auto bytes = encode_heartbeat_payload();

    EXPECT_TRUE(bytes.empty());
    EXPECT_EQ(decode_heartbeat_payload(bytes), PayloadError::NONE);
}

TEST(HeartbeatPayload, RejectsNonEmptyPayload) {
    const std::vector<uint8_t> bytes = {0x01};

    EXPECT_EQ(
        decode_heartbeat_payload(bytes),
        PayloadError::INVALID_SIZE
    );
}

TEST(TractorStatePayload, EncodesExactly24Bytes) {
    TractorStatePayload payload;

    payload.tractor_id = "TRACTOR-01";
    payload.speed_mps = 12.34;
    payload.heading_deg = 90.5;
    payload.engine_rpm = 2500;
    payload.pto_rpm = 540;

    const auto bytes = encode_tractor_state_payload(payload);

    const std::vector<uint8_t> expected = {
        // tractor_id: 16 bytes
        0x54, 0x52, 0x41, 0x43, 0x54,
        0x4F, 0x52, 0x2D, 0x30, 0x31,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

        // speed: 1234 = 0x04D2
        0x04, 0xD2,

        // heading: 905 = 0x0389
        0x03, 0x89,

        // engine_rpm: 2500 = 0x09C4
        0x09, 0xC4,

        // pto_rpm: 540 = 0x021C
        0x02, 0x1C
    };

    EXPECT_EQ(bytes.size(), 24);
    EXPECT_EQ(bytes, expected);
}

TEST(TractorStatePayload, DecodesPayloadCorrectly) {
    TractorStatePayload original;

    original.tractor_id = "TRACTOR-01";
    original.speed_mps = 12.34;
    original.heading_deg = 90.5;
    original.engine_rpm = 2500;
    original.pto_rpm = 540;

    const auto bytes = encode_tractor_state_payload(original);
    const auto decoded = decode_tractor_state_payload(bytes);

    ASSERT_TRUE(decoded.ok());

    EXPECT_EQ(decoded.value.tractor_id, "TRACTOR-01");
    EXPECT_DOUBLE_EQ(decoded.value.speed_mps, 12.34);
    EXPECT_DOUBLE_EQ(decoded.value.heading_deg, 90.5);
    EXPECT_EQ(decoded.value.engine_rpm, 2500);
    EXPECT_EQ(decoded.value.pto_rpm, 540);
}

TEST(TractorStatePayload, RejectsImplicitRounding) {
    TractorStatePayload payload;

    payload.tractor_id = "TRACTOR-01";
    payload.speed_mps = 1.234;

    EXPECT_THROW(
        encode_tractor_state_payload(payload),
        std::invalid_argument
    );
}


TEST(TractorStatePayload, AcceptsMaximumSpeed) {
    TractorStatePayload payload;
    payload.tractor_id = "TRACTOR-01";
    payload.speed_mps = 30.00;

    EXPECT_NO_THROW(encode_tractor_state_payload(payload));
}

TEST(TractorStatePayload, RejectsSpeedAboveMaximum) {
    TractorStatePayload payload;
    payload.tractor_id = "TRACTOR-01";
    payload.speed_mps = 30.0000000001;

    EXPECT_THROW(
        encode_tractor_state_payload(payload),
        std::invalid_argument
    );
}

TEST(TractorStatePayload, AcceptsMaximumHeading) {
    TractorStatePayload payload;
    payload.tractor_id = "TRACTOR-01";
    payload.heading_deg = 359.9;

    EXPECT_NO_THROW(encode_tractor_state_payload(payload));
}

TEST(TractorStatePayload, RejectsHeadingAboveMaximum) {
    TractorStatePayload payload;
    payload.tractor_id = "TRACTOR-01";
    payload.heading_deg = 359.9000000001;

    EXPECT_THROW(
        encode_tractor_state_payload(payload),
        std::invalid_argument
    );
}

TEST(TractorStatePayload, RejectsInvalidId) {
    TractorStatePayload payload;

    payload.tractor_id = "";

    EXPECT_THROW(
        encode_tractor_state_payload(payload),
        std::invalid_argument
    );
}

TEST(TractorStatePayload, RejectsInvalidPayloadSize) {
    const std::vector<uint8_t> bytes(23, 0);

    const auto decoded = decode_tractor_state_payload(bytes);

    EXPECT_EQ(decoded.error, PayloadError::INVALID_SIZE);
}

TEST(CommandPayload, EncodesSetMode) {
    CommandPayload payload;

    payload.command_id = CommandId::SET_MODE;
    payload.parameter = static_cast<uint16_t>(OperatingMode::AUTO);

    const auto bytes = encode_command_payload(payload);

    const std::vector<uint8_t> expected = {
        0x01, 0x00, 0x00, 0x01
    };

    EXPECT_EQ(bytes.size(), 4);
    EXPECT_EQ(bytes, expected);
}

TEST(CommandPayload, EncodesSetTargetSpeed) {
    CommandPayload payload;

    payload.command_id = CommandId::SET_TARGET_SPEED;
    payload.parameter = 1250;

    const auto bytes = encode_command_payload(payload);

    const std::vector<uint8_t> expected = {
        0x02, 0x00, 0x04, 0xE2
    };

    EXPECT_EQ(bytes, expected);
}

TEST(CommandPayload, DecodesCommandCorrectly) {
    const std::vector<uint8_t> bytes = {
        0x01, 0x00, 0x00, 0x02
    };

    const auto decoded = decode_command_payload(bytes);

    ASSERT_TRUE(decoded.ok());

    EXPECT_EQ(decoded.value.command_id, CommandId::SET_MODE);
    EXPECT_EQ(decoded.value.parameter, 2);
}

TEST(CommandPayload, RejectsNonZeroReservedByte) {
    const std::vector<uint8_t> bytes = {
        0x01, 0x01, 0x00, 0x01
    };

    const auto decoded = decode_command_payload(bytes);

    EXPECT_EQ(decoded.error, PayloadError::INVALID_RESERVED);
}

TEST(CommandPayload, RejectsInvalidMode) {
    CommandPayload payload;

    payload.command_id = CommandId::SET_MODE;
    payload.parameter = 3;

    EXPECT_THROW(
        encode_command_payload(payload),
        std::invalid_argument
    );
}

TEST(CommandPayload, RejectsInvalidTargetSpeed) {
    CommandPayload payload;

    payload.command_id = CommandId::SET_TARGET_SPEED;
    payload.parameter = 3001;

    EXPECT_THROW(
        encode_command_payload(payload),
        std::invalid_argument
    );
}

TEST(CommandPayload, RejectsInvalidSize) {
    const std::vector<uint8_t> bytes = {0x01, 0x00, 0x00};

    const auto decoded = decode_command_payload(bytes);

    EXPECT_EQ(decoded.error, PayloadError::INVALID_SIZE);
}
