# W2 Day 1 & Day 2 Design Review & Evidence Note

## 1. System Architecture & Component Diagram
[Tractor Simulator (10Hz / 100-seq)]
|
v (TelemetryRecord -> serialize_record_128: 128B ASCII + LF)
[TCP Tractor Client]  ---(IPv4 TCP Port 5051 / Byte Stream)--->  [TCP Tractor Server]

SafeSocket (RAII)                                              - SafeSocket (RAII)

send_all()                                                     - LineReader (LF Framing)

LineReader (LF Framing)                                        - parse_and_validate_record()

steady_clock RTT Logger                                        - send_all() (Exact Echo)
|
v
[CSV Logger: evidence/tcp_rtt_*.csv]


## 2. Design Decision Note
1. **沿用自 W1 的模組**：延續 `SafeSocket` 的 RAII 解構子自動 `close(fd)` 與禁止複製 (`= delete`) 設計，升級放入 `include/safe_socket.hpp` 供全專案共用，確保任何連線失敗或 EOF 斷線都不會發生 fd leak。
2. **128-Byte 固定長度契約與驗證 (`include/telemetry_record.hpp`)**：
   - 依序將 7 個欄位轉為逗號分隔字串後，動態計算剩餘長度填入 `'X'` 並以 `\n` (`0x0A`) 結尾，保證總長度恆為 128 bytes，絕不截斷資料欄位。
   - 解析器嚴格檢查總長度 (`128`)、欄位數 (`8`) 與各農機物理量合法範圍 (`speed_mps` 0~30、`heading_deg` 0~360、`engine_rpm` 0~8000、`pto_rpm` 0~2000)，異常一律標記 `INVALID`。
3. **TCP LF Framing (`LineReader`)**：
   - 因 TCP 為無訊息邊界的 Byte Stream，設計 `LineReader` 內部維護 `std::string buffer_`，每次 `recv()` 後檢查 `\n` 位置。若未滿一筆則繼續累積；若合併多筆則以 `substr` 切出第一筆並保留剩餘字元；若遇 EOF 仍有未結尾殘留字元則回報 `TRUNCATED_AT_EOF`。

## 3. Day 1 Packet Capture Annotations
* **TCP Handshake (`evidence/tcp_echo_local.pcap`, Port 5050, Interface `lo`)**:
  - `SYN`: `127.0.0.1.54072 > 127.0.0.1.5050: Flags [S], seq 998781681, length 0`
  - `SYN/ACK`: `127.0.0.1.5050 > 127.0.0.1.54072: Flags [S.], seq 3070001869, ack 998781682, length 0`
  - `ACK`: `127.0.0.1.54072 > 127.0.0.1.5050: Flags [.], ack 1, length 0`
  - `Data + Echo`: Client 送出 `Flags [P.], seq 1:26, length 25`，Server 確認後原樣回傳 `length 25`。
* **UDP Datagram (`evidence/udp_probe_local.pcap`, Port 5052, Interface `lo`)**:
  - `127.0.0.1.54441 > 127.0.0.1.5052: UDP, length 128`
  - 單一 UDP datagram 完整攜帶 128 bytes 農機測試 payload，無連線建立交握。

## 4. Day 2 TCP RTT Summary (Nearest-Rank Percentile, N=100)
| Test ID | Run ID | Recv Buffer | Success / Attempts | Min (us) | P50 (us) | P95 (us) | P99 (us) | Max (us) |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **T01** | `L1_TCP_T01` | 256 B | 100 / 100 | 10.60 | 11.69 | 114.66 | 365.36 | 1709.54 |
| **T02** | `L1_TCP_T02_SMALLBUF` | 16 B | 100 / 100 | 21.47 | 30.13 | 74.02 | 142.81 | 174.08 |
| **T03** | `L1_TCP_T03_DOWN` | 256 B | 0 / 1 (Expected Fail) | NA | NA | NA | NA | NA (`CONNECT_FAIL`) |
