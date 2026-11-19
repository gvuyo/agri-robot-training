#include "safe_socket.hpp"
#include "telemetry_record.hpp"
#include <iostream>
#include <fstream>
#include <chrono>
#include <thread>
#include <cstring>
#include <arpa/inet.h>

int main(int argc, char* argv[]) {
    std::string target_ip = "127.0.0.1";
    int port = 5052;
    int total_slots = 30;
    int rate_hz = 10;
    int skip_seq = -1;
    int dup_seq = -1;
    int reorder_seq = -1;
    int invalid_seq = -1;
    std::string run_id = "L1_UDP_T04";
    std::string tx_csv_path = "evidence/udp_tx_t04.csv";

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--ip" && i + 1 < argc) target_ip = argv[++i];
        else if (arg == "--port" && i + 1 < argc) port = std::stoi(argv[++i]);
        else if (arg == "--slots" && i + 1 < argc) total_slots = std::stoi(argv[++i]);
        else if (arg == "--rate" && i + 1 < argc) rate_hz = std::stoi(argv[++i]);
        else if (arg == "--skip-seq" && i + 1 < argc) skip_seq = std::stoi(argv[++i]);
        else if (arg == "--dup-seq" && i + 1 < argc) dup_seq = std::stoi(argv[++i]);
        else if (arg == "--reorder-seq" && i + 1 < argc) reorder_seq = std::stoi(argv[++i]);
        else if (arg == "--invalid-seq" && i + 1 < argc) invalid_seq = std::stoi(argv[++i]);
        else if (arg == "--run-id" && i + 1 < argc) run_id = argv[++i];
        else if (arg == "--csv" && i + 1 < argc) tx_csv_path = argv[++i];
    }

    std::ofstream csv_file(tx_csv_path);
    if (!csv_file.is_open()) {
        std::cerr << "[UDP Sender] 無法開啟 Tx CSV: " << tx_csv_path << "\n";
        return 1;
    }
    csv_file << "run_id,seq_id,scheduled_mono_ns,actual_send_mono_ns,action,send_result,bytes\n";

    SafeSocket sock(socket(AF_INET, SOCK_DGRAM, 0));
    if (!sock.valid()) {
        std::perror("[UDP Sender] socket 建立失敗");
        return 1;
    }

    struct sockaddr_in dest_addr;
    std::memset(&dest_addr, 0, sizeof(dest_addr));
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(static_cast<uint16_t>(port));
    if (inet_pton(AF_INET, target_ip.c_str(), &dest_addr.sin_addr) <= 0) {
        std::cerr << "[UDP Sender] 無效的目標 IP: " << target_ip << "\n";
        return 1;
    }

    std::cout << "[UDP Sender] 啟動! 目標 " << target_ip << ":" << port
              << " | run_id=" << run_id
              << " | slots=" << total_slots << " @ " << rate_hz << " Hz\n";

    const auto period_ns = std::chrono::nanoseconds(1000000000LL / rate_hz);
    const auto start_tp = std::chrono::steady_clock::now();

    int scheduled_count = 0;
    int skipped_count = 0;
    int attempt_count = 0;
    int ok_count = 0;
    int err_count = 0;

    std::string delayed_reorder_payload;
    int delayed_reorder_seq = -1;
    int64_t delayed_sched_ns = 0;

    auto send_datagram = [&](int seq_id, int64_t sched_ns, const std::string& payload, const std::string& action_label) {
        attempt_count++;
        int64_t actual_ns = get_monotonic_ns();
        ssize_t sent = sendto(sock.get(), payload.data(), payload.size(), 0,
                              reinterpret_cast<const struct sockaddr*>(&dest_addr), sizeof(dest_addr));
        if (sent == static_cast<ssize_t>(payload.size())) {
            ok_count++;
            csv_file << run_id << "," << seq_id << "," << sched_ns << "," << actual_ns
                     << "," << action_label << ",OK," << sent << "\n";
        } else {
            err_count++;
            std::string err_str = std::string("ERR:") + std::strerror(errno);
            csv_file << run_id << "," << seq_id << "," << sched_ns << "," << actual_ns
                     << "," << action_label << "," << err_str << ",0\n";
        }
    };

    for (int seq = 0; seq < total_slots; ++seq) {
        auto target_tp = start_tp + period_ns * seq;
        std::this_thread::sleep_until(target_tp);

        int64_t sched_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                               target_tp.time_since_epoch()).count();
        scheduled_count++;

        if (seq == skip_seq) {
            skipped_count++;
            csv_file << run_id << "," << seq << "," << sched_ns << ",NA,SKIPPED,SKIPPED_INTENTIONALLY,0\n";
            std::cout << "[UDP Sender] 時槽 seq=" << seq << " 已刻意略過 (SKIPPED)\n";
            continue;
        }

        TelemetryRecord rec = generate_simulated_record(seq);
        std::string payload;
        if (seq == invalid_seq) {
            rec.speed_mps = 99.90;
        }
        if (!serialize_record_128(rec, payload)) {
            err_count++;
            csv_file << run_id << "," << seq << "," << sched_ns << ",NA,SERIALIZE_FAIL,ERR_SERIALIZE,0\n";
            continue;
        }

        if (seq == reorder_seq) {
            delayed_reorder_payload = payload;
            delayed_reorder_seq = seq;
            delayed_sched_ns = sched_ns;
            std::cout << "[UDP Sender] 時槽 seq=" << seq << " 暫存延後發送 (測試 REORDER)\n";
            continue;
        }

        send_datagram(seq, sched_ns, payload, "SENT_ATTEMPT");

        if (seq == dup_seq) {
            send_datagram(seq, sched_ns, payload, "SENT_ATTEMPT_DUP");
            std::cout << "[UDP Sender] 時槽 seq=" << seq << " 已重複發送 (測試 DUPLICATE)\n";
        }

        if (delayed_reorder_seq >= 0) {
            send_datagram(delayed_reorder_seq, delayed_sched_ns, delayed_reorder_payload, "SENT_ATTEMPT_REORDERED");
            std::cout << "[UDP Sender] 補送延遲的 seq=" << delayed_reorder_seq << " (觸發 REORDER)\n";
            delayed_reorder_seq = -1;
        }
    }

    std::cout << "\n================ UDP Sender Summary (" << run_id << ") ================\n"
              << " Scheduled Slots      : " << scheduled_count << "\n"
              << " Intentionally Skipped: " << skipped_count << "\n"
              << " Send Attempts        : " << attempt_count << "\n"
              << " Send OK / Error      : " << ok_count << " / " << err_count << "\n"
              << " Tx CSV Saved         : " << tx_csv_path << "\n"
              << "====================================================================\n";
    return 0;
}
