#include "protocol_payload.hpp"

#include <cmath>
#include <stdexcept>

namespace agri {
namespace protocol {

namespace {

constexpr size_t TRACTOR_STATE_SIZE = 24;
constexpr size_t COMMAND_SIZE = 4;
constexpr size_t TRACTOR_ID_SIZE = 16;

void write_u16(std::vector<uint8_t>& out, uint16_t value) {
    out.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>(value & 0xFF));
}

uint16_t read_u16(const std::vector<uint8_t>& data, size_t offset) {
    return (static_cast<uint16_t>(data[offset]) << 8) |
           static_cast<uint16_t>(data[offset + 1]);
}

bool valid_tractor_id(const std::string& id) {
    if (id.empty() || id.size() > TRACTOR_ID_SIZE) {
        return false;
    }

    for (unsigned char ch : id) {
        if (ch < 0x20 || ch > 0x7E) {
            return false;
        }
    }

    return true;
}

// Accept decimal values at the specified precision.
// The tolerance only compensates for floating-point representation;
// it does not permit decimal rounding.
bool scale_exactly(double value,
                   double scale,
                   uint16_t maximum,
                   uint16_t& encoded) {
    const double max_value =
        static_cast<double>(maximum) / scale;

    if (!std::isfinite(value) ||
        value < 0.0 ||
        value > max_value) {
        return false;
    }

    const double scaled = value * scale;
    const double nearest = std::round(scaled);

    // Tolerance only compensates for floating-point representation.
    if (std::fabs(scaled - nearest) > 1e-9) {
        return false;
    }

    if (nearest < 0.0 || nearest > maximum) {
        return false;
    }

    encoded = static_cast<uint16_t>(nearest);
    return true;
}

bool valid_command(const CommandPayload& payload) {
    switch (payload.command_id) {
        case CommandId::SET_MODE:
            return payload.parameter <=
                   static_cast<uint16_t>(OperatingMode::ESTOP);

        case CommandId::SET_TARGET_SPEED:
            return payload.parameter <= 3000;

        default:
            return false;
    }
}

} // namespace

std::vector<uint8_t> encode_heartbeat_payload() {
    return {};
}

PayloadError decode_heartbeat_payload(
    const std::vector<uint8_t>& data) {
    if (!data.empty()) {
        return PayloadError::INVALID_SIZE;
    }

    return PayloadError::NONE;
}

std::vector<uint8_t> encode_tractor_state_payload(
    const TractorStatePayload& payload) {

    if (!valid_tractor_id(payload.tractor_id)) {
        throw std::invalid_argument("Invalid tractor_id");
    }

    uint16_t speed_encoded = 0;
    uint16_t heading_encoded = 0;

    if (!scale_exactly(payload.speed_mps, 100.0, 3000,
                       speed_encoded)) {
        throw std::invalid_argument("Invalid speed_mps");
    }

    if (!scale_exactly(payload.heading_deg, 10.0, 3599,
                       heading_encoded)) {
        throw std::invalid_argument("Invalid heading_deg");
    }

    if (payload.engine_rpm > 8000) {
        throw std::invalid_argument("Invalid engine_rpm");
    }

    if (payload.pto_rpm > 2000) {
        throw std::invalid_argument("Invalid pto_rpm");
    }

    std::vector<uint8_t> out;
    out.reserve(TRACTOR_STATE_SIZE);

    // tractor_id: ASCII[16], zero-padded
    for (size_t i = 0; i < TRACTOR_ID_SIZE; ++i) {
        if (i < payload.tractor_id.size()) {
            out.push_back(
                static_cast<uint8_t>(payload.tractor_id[i])
            );
        } else {
            out.push_back(0x00);
        }
    }

    // speed_mps * 100
    write_u16(out, speed_encoded);

    // heading_deg * 10
    write_u16(out, heading_encoded);

    write_u16(out, payload.engine_rpm);
    write_u16(out, payload.pto_rpm);

    return out;
}

PayloadResult<TractorStatePayload> decode_tractor_state_payload(
    const std::vector<uint8_t>& data) {

    PayloadResult<TractorStatePayload> result;

    if (data.size() != TRACTOR_STATE_SIZE) {
        result.error = PayloadError::INVALID_SIZE;
        return result;
    }

    std::string tractor_id;
    bool padding_started = false;

    for (size_t i = 0; i < TRACTOR_ID_SIZE; ++i) {
        const uint8_t ch = data[i];

        if (ch == 0x00) {
            padding_started = true;
            continue;
        }

        if (padding_started || ch < 0x20 || ch > 0x7E) {
            result.error = PayloadError::INVALID_TRACTOR_ID;
            return result;
        }

        tractor_id.push_back(static_cast<char>(ch));
    }

    if (tractor_id.empty()) {
        result.error = PayloadError::INVALID_TRACTOR_ID;
        return result;
    }

    const uint16_t speed_encoded = read_u16(data, 16);
    const uint16_t heading_encoded = read_u16(data, 18);
    const uint16_t engine_rpm = read_u16(data, 20);
    const uint16_t pto_rpm = read_u16(data, 22);

    if (speed_encoded > 3000 ||
        heading_encoded > 3599 ||
        engine_rpm > 8000 ||
        pto_rpm > 2000) {
        result.error = PayloadError::INVALID_VALUE;
        return result;
    }

    result.value.tractor_id = tractor_id;
    result.value.speed_mps = speed_encoded / 100.0;
    result.value.heading_deg = heading_encoded / 10.0;
    result.value.engine_rpm = engine_rpm;
    result.value.pto_rpm = pto_rpm;

    return result;
}

std::vector<uint8_t> encode_command_payload(
    const CommandPayload& payload) {

    if (!valid_command(payload)) {
        throw std::invalid_argument("Invalid command");
    }

    std::vector<uint8_t> out;
    out.reserve(COMMAND_SIZE);

    out.push_back(static_cast<uint8_t>(payload.command_id));

    // Reserved byte must always be zero.
    out.push_back(0x00);

    write_u16(out, payload.parameter);

    return out;
}

PayloadResult<CommandPayload> decode_command_payload(
    const std::vector<uint8_t>& data) {

    PayloadResult<CommandPayload> result;

    if (data.size() != COMMAND_SIZE) {
        result.error = PayloadError::INVALID_SIZE;
        return result;
    }

    if (data[1] != 0x00) {
        result.error = PayloadError::INVALID_RESERVED;
        return result;
    }

    const uint8_t raw_command = data[0];

    if (raw_command != static_cast<uint8_t>(CommandId::SET_MODE) &&
        raw_command != static_cast<uint8_t>(CommandId::SET_TARGET_SPEED)) {
        result.error = PayloadError::INVALID_COMMAND;
        return result;
    }

    CommandPayload payload;
    payload.command_id = static_cast<CommandId>(raw_command);
    payload.parameter = read_u16(data, 2);

    if (!valid_command(payload)) {
        result.error = PayloadError::INVALID_VALUE;
        return result;
    }

    result.value = payload;
    return result;
}

} // namespace protocol
} // namespace agri
