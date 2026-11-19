# Agricultural Robot Communication Foundation (W1 & W2)
國立虎尾科技大學 行動智慧通訊實驗室 (NFU / MIC Lab) — ROS2-ISOBUS 通訊基礎訓練。

## Clean Checkout Build & Run (C++17 / CMake)
```bash
git clone https://github.com/gvuyo/agri-robot-training.git
cd agri-robot-training
cmake -B build && cmake --build build

# TCP Tractor (Port 5051)
./build/tcp_tractor_server --port 5051
./build/tcp_tractor_client --ip 127.0.0.1 --port 5051 --count 100 --run-id L1_TCP_T01 --csv evidence/tcp_rtt_t01.csv

# UDP Telemetry 10Hz (Port 5052)
./build/udp_telemetry_receiver --port 5052 --run-id L1_UDP_T04 --csv evidence/udp_rx_t04.csv --timeout 5
./build/udp_telemetry_sender --ip 127.0.0.1 --port 5052 --slots 30 --rate 10 --run-id L1_UDP_T04 --csv evidence/udp_tx_t04.csv
```

完整測試矩陣 (T01–T11)、Run Manifest 與 TCP/UDP 工程比較分析請見 `evidence/w2_final_report.md`。
