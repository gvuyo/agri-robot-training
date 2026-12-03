#ifndef AGRI_PROTOCOL_PAYLOAD_HPP
#define AGRI_PROTOCOL_PAYLOAD_HPP

#include <cstdint>
#include <string>
#include <vector>

namespace agri {
namespace protocol {

enum class PayloadError {
    NONE,
    INVALID_SIZE,
    INVALID_TRACTOR_ID,
    INVALID_VALUE,
    INVALID_COMMAND,
    INVALID_RESERVED
};

template <typename T>
struct PayloadResult {
    T value{};
    PayloadError error = PayloadError::NONE;

    bool ok() const {
        return error == PayloadError::NONE;
    }
};

struct TractorStatePayload {
    std::string tractor_id;
    double speed_mps = 0.0;
    double heading_deg = 0.0;
    uint16_t engine_rpm = 0;
    uint16_t pto_rpm = 0;
};

enum class CommandId : uint8_t {
    SET_MODE = 0x01,
    SET_TARGET_SPEED = 0x02
};

enum class OperatingMode : uint16_t {
    MANUAL = 0,
    AUTO = 1,
    ESTOP = 2
};

struct CommandPayload {
    CommandId command_id = CommandId::SET_MODE;
    uint16_t parameter = 0;
};

// HEARTBEAT: payload length = 0
std::vector<uint8_t> encode_heartbeat_payload();
PayloadError decode_heartbeat_payload(
    const std::vector<uint8_t>& data
);

// TRACTOR_STATE: payload length = 24
std::vector<uint8_t> encode_tractor_state_payload(
    const TractorStatePayload& payload
);

PayloadResult<TractorStatePayload> decode_tractor_state_payload(
    const std::vector<uint8_t>& data
);

// COMMAND: payload length = 4
std::vector<uint8_t> encode_command_payload(
    const CommandPayload& payload
);

PayloadResult<CommandPayload> decode_command_payload(
    const std::vector<uint8_t>& data
);

} // namespace protocol
} // namespace agri

#endif
