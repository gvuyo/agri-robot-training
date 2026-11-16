#include "safe_socket.hpp"
#include "telemetry_record.hpp"
#include <iostream>
#include <cstring>
#include <netinet/in.h>
#include <arpa/inet.h>

void handle_tractor_client(SafeSocket client_sock, size_t recv_buf_size) {
    LineReader reader(recv_buf_size);
    std::string line;
    std::string err;
    size_t valid_count = 0;
    size_t invalid_count = 0;

    while (true) {
        int status = reader.read_line(client_sock.get(), line, err);
        if (status == 0) {
            std::cout << "[TCP Server] 客戶端正常關閉連線 (EOF)。累計有效: "
                      << valid_count << ", 無效: " << invalid_count << "\n";
            break;
        }
        if (status < 0) {
            std::cerr << "[TCP Server] 讀取異常或半筆中斷: " << err << "\n";
            break;
        }

        ParseResult parsed = parse_and_validate_record(line);
        if (parsed.is_valid) {
            valid_count++;
        } else {
            invalid_count++;
            std::cerr << "[TCP Server] 收到 INVALID 紀錄! 原因: " << parsed.reason << "\n";
        }

        // 依 W2 契約：TCP Server 必須逐筆原樣 Echo 回傳
        if (!send_all(client_sock.get(), line.data(), line.size())) {
            std::cerr << "[TCP Server] 回傳 Echo 失敗，中斷目前客戶端連線。\n";
            break;
        }
    }
}

int main(int argc, char* argv[]) {
    int port = 5051;
    size_t recv_buf_size = 256; // 可透過 --recv-buf 縮小以測試 T02

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--port" && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        } else if (arg == "--recv-buf" && i + 1 < argc) {
            recv_buf_size = static_cast<size_t>(std::stoul(argv[++i]));
        }
    }

    SafeSocket server_sock(socket(AF_INET, SOCK_STREAM, 0));
    if (!server_sock.valid()) {
        std::perror("[TCP Server] socket 建立失敗");
        return 1;
    }

    int opt = 1;
    if (setsockopt(server_sock.get(), SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        std::perror("[TCP Server] setsockopt 失敗");
        return 1;
    }

    struct sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<uint16_t>(port));

    if (bind(server_sock.get(), reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::perror("[TCP Server] bind 失敗");
        return 1;
    }

    if (listen(server_sock.get(), 5) < 0) {
        std::perror("[TCP Server] listen 失敗");
        return 1;
    }

    std::cout << "[TCP Server] 啟動成功！監聽 Port " << port
              << " (單次 recv buffer = " << recv_buf_size << " bytes)...\n";

    while (true) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_fd = accept(server_sock.get(), reinterpret_cast<struct sockaddr*>(&client_addr), &client_len);
        if (client_fd < 0) {
            if (errno == EINTR) continue;
            std::perror("[TCP Server] accept 失敗");
            continue;
        }

        SafeSocket client_sock(client_fd);
        char ip_str[INET_ADDRSTRLEN] = {0};
        inet_ntop(AF_INET, &client_addr.sin_addr, ip_str, sizeof(ip_str));
        std::cout << "\n[TCP Server] 接受連線來自 " << ip_str << ":" << ntohs(client_addr.sin_port)
                  << " (fd=" << client_sock.get() << ")\n";

        handle_tractor_client(std::move(client_sock), recv_buf_size);
        std::cout << "[TCP Server] 客戶端資源已透過 RAII 釋放，繼續等待下一個連線...\n";
    }

    return 0;
}
