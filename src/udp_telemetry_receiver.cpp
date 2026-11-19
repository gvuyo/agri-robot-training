#include "safe_socket.hpp"
#include "telemetry_record.hpp"
#include <iostream>
#include <fstream>
#include <unordered_set>
#include <iomanip>
#include <cstring>
#include <arpa/inet.h>
#include <sys/time.h>

int main(int argc, char* argv[]) {
    int port = 5052;
    int timeout_sec = 4;
    int max_packets = 0;
    std::string run_id = "L1_UDP_T04";
    std::string rx_csv_path = "evidence/udp_rx_t04.csv";

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--port" && i + 1 < argc) port = std::stoi(argv[++i]);
        else if (arg == "--timeout" && i + 1 < argc) timeout_sec = std::stoi(argv[++i]);
        else if (arg == "--max-packets" && i + 1 < argc) max_packets = std::stoi(argv[++i]);
        else if (arg == "--run-id" && i + 1 < argc) run_id = argv[++i];
        else if (arg == "--csv" && i + 1 < argc) rx_csv_path = argv[++i];
    }

    std::ofstream csv_file(rx_csv_path);
    if (!csv_file.is_open()) {
        std::cerr << "[UDP Receiver] 無法開啟 Rx CSV: " << rx_csv_path << "\n";
        return 1;
    }
    csv_file << "run_id,recv_mono_ns,tractor_id,seq_id,payload_bytes,parse_result,event,speed_mps,heading_deg,engine_rpm,pto_rpm\n";

    SafeSocket sock(socket(AF_INET, SOCK_DGRAM, 0));
    if (!sock.valid()) {
        std::perror("[UDP Receiver] socket 建立失敗");
        return 1;
    }

    int opt = 1;
    setsockopt(sock.get(), SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct timeval tv;
    tv.tv_sec = 15;
    tv.tv_usec = 0;
    setsockopt(sock.get(), SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    struct sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<uint16_t>(port));

    if (bind(sock.get(), reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::perror("[UDP Receiver] bind 失敗");
        return 1;
    }

    std::cout << "[UDP Receiver] 監聽 Port " << port << " | run_id=" << run_id
              << " (等待 Sender 發送資料...)\n";

    std::unordered_set<int64_t> seen_seqs;
    int64_t highest_seq = -1;
    bool first_valid_received = false;

    size_t rx_rows = 0;
    size_t unique_valid_seq = 0;
    size_t ok_events = 0;
    size_t gap_events = 0;
    size_t missing_seq_total = 0;
    size_t duplicate_count = 0;
    size_t reorder_count = 0;
    size_t invalid_count = 0;

    char buffer[2048];
    while (true) {
        struct sockaddr_in sender_addr;
        socklen_t sender_len = sizeof(sender_addr);
        ssize_t bytes = recvfrom(sock.get(), buffer, sizeof(buffer), 0,
                                 reinterpret_cast<struct sockaddr*>(&sender_addr), &sender_len);

        if (bytes < 0) {
            if (errno == EINTR) continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                std::cout << "[UDP Receiver] 接收逾時 ("
                          << (first_valid_received ? timeout_sec : 15)
                          << "s 無新封包)，結束本次 Run 接收。\n";
                break;
            }
            std::perror("[UDP Receiver] recvfrom 錯誤");
            break;
        }

        int64_t recv_ns = get_monotonic_ns();
        rx_rows++;

        if (rx_rows == 1) {
            tv.tv_sec = timeout_sec;
            tv.tv_usec = 0;
            setsockopt(sock.get(), SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        }

        std::string raw_datagram(buffer, static_cast<size_t>(bytes));
        ParseResult parsed = parse_and_validate_record(raw_datagram);

        if (!parsed.is_valid) {
            invalid_count++;
            std::string parse_err = "INVALID:" + parsed.reason;
            std::cerr << "[UDP Receiver] 收到不合法封包! bytes=" << bytes
                      << " reason=" << parsed.reason << "\n";
            csv_file << run_id << "," << recv_ns << ",NA,-1," << bytes << ","
                     << parse_err << ",INVALID,NA,NA,NA,NA\n";
        } else {
            int64_t seq = parsed.record.sequence_number;
            std::string event_type = "OK";

            if (!first_valid_received) {
                first_valid_received = true;
                seen_seqs.insert(seq);
                unique_valid_seq++;
                if (seq > 0) {
                    event_type = "FORWARD_GAP";
                    gap_events++;
                    missing_seq_total += static_cast<size_t>(seq);
                    std::cout << "[UDP Receiver] 初始缺號區間: [0.." << (seq - 1) << "] (收到的首筆 seq=" << seq << ")\n";
                } else {
                    ok_events++;
                }
                highest_seq = seq;
            } else if (seen_seqs.count(seq) > 0) {
                event_type = "DUPLICATE";
                duplicate_count++;
                std::cout << "[UDP Receiver] 偵測到 DUPLICATE: seq=" << seq << "\n";
            } else if (seq == highest_seq + 1) {
                event_type = "OK";
                ok_events++;
                seen_seqs.insert(seq);
                unique_valid_seq++;
                highest_seq = seq;
            } else if (seq > highest_seq + 1) {
                event_type = "FORWARD_GAP";
                gap_events++;
                size_t gap_size = static_cast<size_t>(seq - (highest_seq + 1));
                missing_seq_total += gap_size;
                std::cout << "[UDP Receiver] 偵測到 FORWARD_GAP! 缺號區間: ["
                          << (highest_seq + 1) << ".." << (seq - 1)
                          << "] (共缺 " << gap_size << " 筆, 當前收到 seq=" << seq << ")\n";
                seen_seqs.insert(seq);
                unique_valid_seq++;
                highest_seq = seq;
            } else {
                event_type = "REORDER";
                reorder_count++;
                seen_seqs.insert(seq);
                unique_valid_seq++;
                std::cout << "[UDP Receiver] 偵測到 REORDER: seq=" << seq
                          << " (目前最高 seq=" << highest_seq << ")\n";
            }

            csv_file << run_id << "," << recv_ns << ","
                     << parsed.record.tractor_id << ","
                     << seq << ","
                     << bytes << ",OK," << event_type << ","
                     << std::fixed << std::setprecision(2) << parsed.record.speed_mps << ","
                     << std::fixed << std::setprecision(1) << parsed.record.heading_deg << ","
                     << parsed.record.engine_rpm << ","
                     << parsed.record.pto_rpm << "\n";
        }

        if (max_packets > 0 && static_cast<int>(rx_rows) >= max_packets) {
            std::cout << "[UDP Receiver] 已達指定接收筆數 (" << max_packets << ")，結束接收。\n";
            break;
        }
    }

    std::cout << "\n================ UDP Receiver Summary (" << run_id << ") ================\n"
              << " Total Rx Rows (Datagrams): " << rx_rows << "\n"
              << " Unique Valid Sequence IDs: " << unique_valid_seq << "\n"
              << " Event Breakdown:\n"
              << "   - OK                   : " << ok_events << "\n"
              << "   - FORWARD_GAP Events   : " << gap_events << " (Initial unreceived seqs: " << missing_seq_total << ")\n"
              << "   - DUPLICATE Count      : " << duplicate_count << "\n"
              << "   - REORDER Count        : " << reorder_count << "\n"
              << "   - INVALID Count        : " << invalid_count << "\n"
              << " Rx CSV Saved             : " << rx_csv_path << "\n"
              << "=======================================================================\n";
    return 0;
}
