#include "safe_socket.hpp"
#include "telemetry_record.hpp"
#include <iostream>
#include <fstream>
#include <vector>
#include <algorithm>
#include <iomanip>
#include <cmath>
#include <cstring>
#include <arpa/inet.h>

// Nearest-rank 分位數演算法 (輸入必須已排序)
double compute_percentile(const std::vector<double>& sorted, double p) {
    if (sorted.empty()) return 0.0;
    if (p <= 0.0) return sorted.front();
    if (p >= 100.0) return sorted.back();
    size_t rank = static_cast<size_t>(std::ceil((p / 100.0) * static_cast<double>(sorted.size())));
    if (rank == 0) rank = 1;
    return sorted[rank - 1];
}

int main(int argc, char* argv[]) {
    std::string server_ip = "127.0.0.1";
    int port = 5051;
    int count = 100;
    size_t recv_buf_size = 256; // 可設為 16 測試 T02 小型接收 buffer
    std::string run_id = "L1_TCP_T01";
    std::string csv_path = "evidence/tcp_rtt_local.csv";

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--ip" && i + 1 < argc) server_ip = argv[++i];
        else if (arg == "--port" && i + 1 < argc) port = std::stoi(argv[++i]);
        else if (arg == "--count" && i + 1 < argc) count = std::stoi(argv[++i]);
        else if (arg == "--recv-buf" && i + 1 < argc) recv_buf_size = static_cast<size_t>(std::stoul(argv[++i]));
        else if (arg == "--run-id" && i + 1 < argc) run_id = argv[++i];
        else if (arg == "--csv" && i + 1 < argc) csv_path = argv[++i];
    }

    std::ofstream csv_file(csv_path);
    if (!csv_file.is_open()) {
        std::cerr << "[TCP Client] 無法開啟 CSV 輸出檔: " << csv_path << "\n";
        return 1;
    }
    // 寫入第 07 節規定的 TCP RTT CSV 標頭
    csv_file << "run_id,seq_id,payload_bytes,rtt_us,result\n";

    SafeSocket sock(socket(AF_INET, SOCK_STREAM, 0));
    if (!sock.valid()) {
        std::perror("[TCP Client] socket 建立失敗");
        return 1;
    }

    struct sockaddr_in serv_addr;
    std::memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(static_cast<uint16_t>(port));
    if (inet_pton(AF_INET, server_ip.c_str(), &serv_addr.sin_addr) <= 0) {
        std::cerr << "[TCP Client] 無效的 IP 地址: " << server_ip << "\n";
        return 1;
    }

    if (connect(sock.get(), reinterpret_cast<struct sockaddr*>(&serv_addr), sizeof(serv_addr)) < 0) {
        std::string err_msg = std::string("CONNECT_FAIL:") + std::strerror(errno);
        std::cerr << "[TCP Client] 連線至 " << server_ip << ":" << port << " 失敗 (" << err_msg << ")\n";
        // 記錄一筆連線失敗列至 CSV 供 T03 佐證
        csv_file << run_id << ",0,128,NA," << err_msg << "\n";
        return 1;
    }

    std::cout << "[TCP Client] 成功連線至 " << server_ip << ":" << port
              << " | run_id=" << run_id
              << " | recv_buf=" << recv_buf_size << " bytes\n";

    LineReader reader(recv_buf_size);
    std::vector<double> rtt_samples_us;
    int success_count = 0;
    int fail_count = 0;

    for (int seq = 0; seq < count; ++seq) {
        TelemetryRecord rec = generate_simulated_record(seq);
        std::string tx_payload;
        if (!serialize_record_128(rec, tx_payload)) {
            std::cerr << "[TCP Client] 序列化失敗 seq=" << seq << "\n";
            csv_file << run_id << "," << seq << ",0,NA,SERIALIZE_FAIL\n";
            fail_count++;
            continue;
        }

        // 量測起點：t_begin_send (Client-side monotonic clock)
        auto t_begin = std::chrono::steady_clock::now();

        if (!send_all(sock.get(), tx_payload.data(), tx_payload.size())) {
            std::string reason = std::string("SEND_FAIL:") + std::strerror(errno);
            std::cerr << "[TCP Client] 發送失敗 seq=" << seq << " (" << reason << ")\n";
            csv_file << run_id << "," << seq << "," << tx_payload.size() << ",NA," << reason << "\n";
            fail_count++;
            break;
        }

        std::string rx_line;
        std::string read_err;
        int status = reader.read_line(sock.get(), rx_line, read_err);

        // 量測終點：t_complete_response (收齊包含 LF 的完整回覆)
        auto t_complete = std::chrono::steady_clock::now();

        if (status <= 0) {
            std::string reason = "RECV_FAIL:" + read_err;
            std::cerr << "[TCP Client] 接收中斷 seq=" << seq << " (" << reason << ")\n";
            csv_file << run_id << "," << seq << "," << tx_payload.size() << ",NA," << reason << "\n";
            fail_count++;
            break;
        }

        ParseResult parsed = parse_and_validate_record(rx_line);
        if (!parsed.is_valid) {
            std::string reason = "INVALID_ECHO:" + parsed.reason;
            csv_file << run_id << "," << seq << "," << rx_line.size() << ",NA," << reason << "\n";
            fail_count++;
            continue;
        }

        if (parsed.record.sequence_number != seq || rx_line != tx_payload) {
            csv_file << run_id << "," << seq << "," << rx_line.size() << ",NA,CONTENT_OR_SEQ_MISMATCH\n";
            fail_count++;
            continue;
        }

        double rtt_us = std::chrono::duration<double, std::micro>(t_complete - t_begin).count();
        rtt_samples_us.push_back(rtt_us);
        success_count++;

        csv_file << run_id << "," << seq << "," << rx_line.size() << ","
                 << std::fixed << std::setprecision(2) << rtt_us << ",OK\n";
    }

    std::cout << "\n================ TCP Run Summary (" << run_id << ") ================\n";
    std::cout << " Attempts : " << count << " | Success : " << success_count << " | Failures : " << fail_count << "\n";

    if (!rtt_samples_us.empty()) {
        std::sort(rtt_samples_us.begin(), rtt_samples_us.end());
        double min_v = rtt_samples_us.front();
        double p50_v = compute_percentile(rtt_samples_us, 50.0);
        double p95_v = compute_percentile(rtt_samples_us, 95.0);
        double p99_v = compute_percentile(rtt_samples_us, 99.0);
        double max_v = rtt_samples_us.back();

        std::cout << std::fixed << std::setprecision(2);
        std::cout << " RTT (us) [Nearest-Rank Method, N=" << rtt_samples_us.size() << "]:\n";
        std::cout << "   Min : " << min_v << " us\n"
                  << "   P50 : " << p50_v << " us\n"
                  << "   P95 : " << p95_v << " us\n"
                  << "   P99 : " << p99_v << " us\n"
                  << "   Max : " << max_v << " us\n";
    }
    std::cout << " CSV Saved: " << csv_path << "\n";
    std::cout << "================================================================\n";

    return fail_count == 0 ? 0 : 2;
}
