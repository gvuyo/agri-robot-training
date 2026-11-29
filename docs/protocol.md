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

## 7. Open Design Items
Define the exact payload layouts for all three types.
Define integer/float scaling and field units.
Define sequence reset and timestamp origin rules.
Finalize error codes and test vectors.
