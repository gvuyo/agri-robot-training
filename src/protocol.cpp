#include "protocol.hpp"

#include <stdexcept>

namespace agri {
namespace protocol {

namespace {

void write_u16(std::vector<uint8_t>& out,
               uint16_t value) {
    out.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>(value & 0xFF));
}

void write_u32(std::vector<uint8_t>& out,
               uint32_t value) {
    out.push_back(static_cast<uint8_t>((value >> 24) & 0xFF));
    out.push_back(static_cast<uint8_t>((value >> 16) & 0xFF));
    out.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>(value & 0xFF));
}

void write_u64(std::vector<uint8_t>& out,
               uint64_t value) {
    for (int shift = 56; shift >= 0; shift -= 8) {
        out.push_back(
            static_cast<uint8_t>((value >> shift) & 0xFF)
        );
    }
}

uint16_t read_u16(const std::vector<uint8_t>& data,
                  size_t offset) {
    return (static_cast<uint16_t>(data[offset]) << 8) |
           static_cast<uint16_t>(data[offset + 1]);
}

uint32_t read_u32(const std::vector<uint8_t>& data,
                  size_t offset) {
    return (static_cast<uint32_t>(data[offset]) << 24) |
           (static_cast<uint32_t>(data[offset + 1]) << 16) |
           (static_cast<uint32_t>(data[offset + 2]) << 8) |
           static_cast<uint32_t>(data[offset + 3]);
}

uint64_t read_u64(const std::vector<uint8_t>& data,
                  size_t offset) {
    uint64_t value = 0;

    for (size_t i = 0; i < 8; ++i) {
        value = (value << 8) | data[offset + i];
    }

    return value;
}

bool valid_message_type(uint8_t type) {
    return type == static_cast<uint8_t>(MessageType::HEARTBEAT) ||
           type == static_cast<uint8_t>(MessageType::TRACTOR_STATE) ||
           type == static_cast<uint8_t>(MessageType::COMMAND);
}

} // namespace

std::vector<uint8_t> encode_header(const Header& header) {
    if (header.magic != MAGIC) {
        throw std::invalid_argument("Invalid magic");
    }

    if (header.version != VERSION) {
        throw std::invalid_argument("Invalid version");
    }

    if (!valid_message_type(static_cast<uint8_t>(header.type))) {
        throw std::invalid_argument("Invalid message type");
    }

    if (header.payload_length > MAX_PAYLOAD_SIZE) {
        throw std::invalid_argument("Payload too large");
    }

    std::vector<uint8_t> out;
    out.reserve(HEADER_SIZE);

    write_u16(out, header.magic);
    out.push_back(header.version);
    out.push_back(static_cast<uint8_t>(header.type));
    write_u16(out, header.payload_length);
    write_u32(out, header.sequence);
    write_u64(out, header.timestamp_ns);

    return out;
}

DecodeResult decode_header(const std::vector<uint8_t>& data) {
    DecodeResult result;

    if (data.size() != HEADER_SIZE) {
        result.error = ProtocolError::INVALID_SIZE;
        return result;
    }

    Header header;

    header.magic = read_u16(data, 0);
    header.version = data[2];

    const uint8_t raw_type = data[3];

    header.payload_length = read_u16(data, 4);
    header.sequence = read_u32(data, 6);
    header.timestamp_ns = read_u64(data, 10);

    if (header.magic != MAGIC) {
        result.error = ProtocolError::INVALID_MAGIC;
        return result;
    }

    if (header.version != VERSION) {
        result.error = ProtocolError::INVALID_VERSION;
        return result;
    }

    if (!valid_message_type(raw_type)) {
        result.error = ProtocolError::INVALID_TYPE;
        return result;
    }

    if (header.payload_length > MAX_PAYLOAD_SIZE) {
        result.error = ProtocolError::PAYLOAD_TOO_LARGE;
        return result;
    }

    header.type = static_cast<MessageType>(raw_type);

    result.header = header;
    return result;
}

} // namespace protocol
} // namespace agri
