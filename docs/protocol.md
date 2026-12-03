# AgriRobot Protocol Specification v0.1

## 1. Purpose
Define a deterministic binary application protocol.
Transport: TCP byte stream or UDP datagram.
All multi-byte integers use Big-endian byte order.

## 2. Fixed Header (18 bytes)
| Offset | Field | Type | Bytes |
|---|---|---|---|
| 0 | Magic | uint16 | 2 |
| 2 | Version | uint8 | 1 |
| 3 | Type | uint8 | 1 |
| 4 | Payload Length | uint16 | 2 |
| 6 | Sequence | uint32 | 4 |
| 10 | Timestamp | uint64 | 8 |

Magic = 0xA631
Version = 0x01
Maximum payload = 1024 bytes

## 3. Message Types
0x01 = HEARTBEAT
0x02 = TRACTOR_STATE
0x03 = COMMAND

## 4. Timestamp
Unit: nanoseconds.
Source: sender monotonic clock.
Cross-host timestamps require clock-domain validation.

## 5. Framing
UDP: one datagram contains one complete message.
TCP: accumulate header and payload using length field.
Total size = 18 + payload_length.
Never send raw C++ struct memory.

## 6. Validation
Reject wrong magic or unsupported version.
Reject unknown type and payload length > 1024.
Reject truncated header or payload.
Detect duplicate sequence per sender and run.
Do not use invalid packets to update tractor state.

## 7. Payload Definitions

### 7.1 HEARTBEAT (0x01)
Payload length: 0 bytes.
Header sequence and timestamp identify the update.

### 7.2 TRACTOR_STATE (0x02)
Payload length: exactly 24 bytes.

| Offset | Field | Type | Encoding |
|---|---|---|---|
| 0 | tractor_id | ASCII[16] | Zero-padded |
| 16 | speed | uint16 | m/s x 100 |
| 18 | heading | uint16 | degrees x 10 |
| 20 | engine_rpm | uint16 | rpm |
| 22 | pto_rpm | uint16 | rpm |

Allowed ranges:
- tractor_id: 1-16 printable ASCII bytes, right-padded with 0x00.
- speed: 0-3000 (0.00-30.00 m/s).
- heading: 0-3599 (0.0-359.9 degrees).
- engine_rpm: 0-8000.
- pto_rpm: 0-2000.

All integer fields use Big-endian encoding.
Sequence and timestamp are stored in the header.

### 7.3 COMMAND (0x03)
Payload length: exactly 4 bytes.

| Offset | Field | Type |
|---|---|---|
| 0 | command_id | uint8 |
| 1 | reserved | uint8 |
| 2 | parameter | uint16 |

Commands:
- 0x01 SET_MODE: 0=MANUAL, 1=AUTO, 2=ESTOP.
- 0x02 SET_TARGET_SPEED: parameter is m/s x 100, range 0-3000.

Reserved byte must be zero.

## 8. Encoding and Validation Rules

- The fixed header is exactly 18 bytes.
- The complete packet is 18 + payload_length bytes.
- All multi-byte integers use Big-endian encoding.
- Encoders must reject non-finite or out-of-range values.
- Scaled values must be representable at the declared precision.
- Encoders must use explicit byte writes, never raw struct memory.
- Decoders reject truncated headers and payloads.
- Decoders reject excess bytes and type/length mismatches.
- Decoders reject invalid tractor IDs and nonzero reserved bytes.
- Unknown commands and unsupported versions are rejected.
- Invalid messages must not modify application state.

## 9. Sequence and Clock Rules

- Sequence is uint32 and increases for each generated message.
- Sequence starts at zero for each new sender run.
- Sender identity and run boundaries are external metadata.
- Duplicate detection is scoped to a sender and run.
- A receiver must reset sequence state for a new run.
- Sequence wraparound must be handled explicitly.
- Timestamp uses sender steady_clock nanoseconds.
- Cross-host timestamp subtraction is not valid without
  verified clock synchronization and origin conversion.

## 10. Transport Framing

- UDP: exactly one complete message per datagram.
- TCP: first accumulate 18 header bytes.
- Validate magic, version, type and payload length.
- Then accumulate exactly payload_length additional bytes.
- The parser must retain bytes belonging to later messages.
- Maximum payload length is 1024 bytes.
- TCP stream framing is a transport integration requirement.
- The TCP stream parser is not implemented or tested in W3 v0.1.
- W3 v0.1 currently implements message serialization,
  deserialization, validation, and sequence tracking.
## 11. Test Requirements

- Deterministic encoding with fixed test inputs.
- HEARTBEAT, TRACTOR_STATE and COMMAND round-trip tests.
- Wrong magic and unsupported version rejection.
- Truncated header and payload rejection.
- Oversize length and unknown type rejection.
- Duplicate sequence detection.
- Hex dump comparison with reference test vectors.

## 12. Canonical Encoding Rules

### 12.1 Scaled Integer
- speed_mps is encoded as uint16(speed_mps * 100).
- heading_deg is encoded as uint16(heading_deg * 10).
- Both values must be finite and within their defined ranges.
- Input must be representable at the specified precision.
- The encoder must reject values requiring implicit rounding.
- The decoder returns speed / 100.0 and heading / 10.0.
- Floating-point comparison may use a small tolerance
  for binary representation error, not for rounding.

### 12.2 Tractor ID
- The ID contains 1 to 16 printable ASCII bytes (0x20-0x7E).
- Bytes after a shorter ID must be 0x00.
- An ID with exactly 16 characters needs no terminator.
- Embedded 0x00 followed by nonzero data is invalid.
- Empty IDs and non-printable characters are invalid.

### 12.3 COMMAND
- Reserved byte must always equal 0x00.
- SET_MODE parameters: 0=MANUAL, 1=AUTO, 2=ESTOP.
- SET_TARGET_SPEED parameters: 0 through 3000.
- All other command IDs or parameter values are invalid.

### 12.4 Version 0.1 Scope
- This version defines the binary wire format.
- Duplicate tracking is performed by receiver state,
  not by a stateless packet decoder.
- Sender/run identity is managed outside this packet.
- No network transmission or remote actuation is implied
  by successful serialization tests.

## 13. Sequence Tracker Behavior

- The sender starts sequence numbering at zero for each new run.
- The sender increments the sequence for each generated message.
- The receiver tracks received sequence values per (sender_id, run_id).
- The SequenceTracker detects duplicate values within a registered run.
- The SequenceTracker does not enforce sequence ordering or require
  the first received sequence to be zero.
- Before sequence values are reused after uint32 wraparound, the sender
  must end the current run and start a new run with a new run_id.
- The receiver must not infer a wraparound event from the sequence
  value alone.
