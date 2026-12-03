# Agricultural Robot Communication Foundation (W1–W3)

國立虎尾科技大學 行動智慧通訊實驗室 (NFU / MIC Lab) — ROS2-ISOBUS 通訊基礎訓練。

## W1 & W2 — TCP/UDP Communication Foundation

W1 and W2 establish the fundamental communication environment and evaluate TCP/UDP communication performance for agricultural robot telemetry.

### Clean Checkout Build & Run (C++17 / CMake)

```bash
git clone https://github.com/gvuyo/agri-robot-training.git
cd agri-robot-training
cmake -B build && cmake --build build
```

### TCP Tractor (Port 5051)

Start the TCP server:

```bash
./build/tcp_tractor_server --port 5051
```

Run the TCP client:

```bash
./build/tcp_tractor_client --ip 127.0.0.1 --port 5051 --count 100 --run-id L1_TCP_T01 --csv evidence/tcp_rtt_t01.csv
```

### UDP Telemetry 10Hz (Port 5052)

Start the UDP receiver:

```bash
./build/udp_telemetry_receiver --port 5052 --run-id L1_UDP_T04 --csv evidence/udp_rx_t04.csv --timeout 5
```

Run the UDP sender:

```bash
./build/udp_telemetry_sender --ip 127.0.0.1 --port 5052 --slots 30 --rate 10 --run-id L1_UDP_T04 --csv evidence/udp_tx_t04.csv
```

完整測試矩陣 (T01–T11)、Run Manifest 與 TCP/UDP 工程比較分析請見 `evidence/w2_final_report.md`。

---

## W3 — Binary Communication Protocol

W3 introduces a versioned binary communication protocol for agricultural robot telemetry and command messages.

The objective is to define a deterministic, validated, and extensible binary message format for future agricultural robot communication.

### Implemented Components

- **Fixed Header:** 18-byte header with Big-endian encoding.
- **Message Types:** HEARTBEAT, TRACTOR_STATE, and COMMAND.
- **Payload Codec:** Encoding and decoding of message-specific payloads.
- **Frame Codec:** Complete frame serialization and deserialization.
- **Validation:** Header, payload length, message type, field values, and reserved-byte validation.
- **Sequence Tracking:** Duplicate detection scoped by sender identity and run identity.
- **Reference Vectors:** Deterministic hexadecimal test vectors for frame encoding.
- **Boundary Tests:** Validation of numeric limits and rejection of values requiring implicit rounding.

### Protocol Overview

| Field | Description |
|---|---|
| Magic | 0xA631 |
| Version | 0x01 |
| Header Length | 18 bytes |
| Byte Order | Big-endian |
| Maximum Payload | 1024 bytes |

### Supported Message Types

| Message Type | Type ID | Payload Length |
|---|---:|---:|
| HEARTBEAT | 0x01 | 0 bytes |
| TRACTOR_STATE | 0x02 | 24 bytes |
| COMMAND | 0x03 | 4 bytes |

### Build and Test

Configure the project:

```bash
cmake -S . -B build-w3
```

Build:

```bash
cmake --build build-w3 -j2
```

Run all tests:

```bash
ctest --test-dir build-w3 --output-on-failure
```

### Version 0.1 Scope and Limitations

W3 v0.1 implements and tests the binary wire format, message serialization and deserialization, payload validation, frame validation, and sequence tracking.

The current implementation does not include:

- TCP or UDP network transmission of W3 messages.
- A TCP stream parser or transport-layer integration.
- Remote robot actuation or hardware control.

TCP stream framing is documented as a future transport integration requirement. Its implementation and testing are outside the scope of W3 v0.1.

Successful serialization and validation tests demonstrate protocol correctness within the tested cases; they do not demonstrate end-to-end network communication.

### Protocol Documentation

The complete protocol definition, canonical encoding rules, transport framing requirements, and sequence tracking behavior are documented in:

`docs/protocol.md`

### Development Branch

W3 Binary Communication Protocol development is maintained on the `w3-protocol` Git branch.
