#ifndef AGRI_PROTOCOL_HPP
#define AGRI_PROTOCOL_HPP

#include <cstdint>
#include <vector>

namespace agri {
namespace protocol {

constexpr uint16_t MAGIC = 0xA631;
constexpr uint8_t VERSION = 0x01;
constexpr uint16_t MAX_PAYLOAD_SIZE = 1024;
constexpr uint16_t HEADER_SIZE = 18;

enum class MessageType : uint8_t {
    HEARTBEAT = 0x01,
    TRACTOR_STATE = 0x02,
    COMMAND = 0x03
};

struct Header {
    uint16_t magic = MAGIC;
    uint8_t version = VERSION;
    MessageType type = MessageType::HEARTBEAT;
    uint16_t payload_length = 0;
    uint32_t sequence = 0;
    uint64_t timestamp_ns = 0;
};

enum class ProtocolError {
    NONE,
    INVALID_SIZE,
    INVALID_MAGIC,
    INVALID_VERSION,
    INVALID_TYPE,
    PAYLOAD_TOO_LARGE,
    TRUNCATED_HEADER,
    TRUNCATED_PAYLOAD,
    EXCESS_BYTES,
    TYPE_LENGTH_MISMATCH,
    INVALID_PAYLOAD
};

struct DecodeResult {
    Header header;
    ProtocolError error = ProtocolError::NONE;

    bool ok() const {
        return error == ProtocolError::NONE;
    }
};

struct Frame {
    Header header;
    std::vector<uint8_t> payload;
};

struct FrameDecodeResult {
    Frame frame;
    ProtocolError error = ProtocolError::NONE;

    bool ok() const {
        return error == ProtocolError::NONE;
    }
};

std::vector<uint8_t> encode_header(const Header& header);
DecodeResult decode_header(const std::vector<uint8_t>& data);

std::vector<uint8_t> encode_frame(
    const Header& header,
    const std::vector<uint8_t>& payload
);

FrameDecodeResult decode_frame(const std::vector<uint8_t>& data);

} // namespace protocol
} // namespace agri

#endif
