#ifndef SAFE_SOCKET_HPP
#define SAFE_SOCKET_HPP

#include <unistd.h>
#include <sys/socket.h>
#include <cerrno>
#include <cstring>
#include <string>
#include <vector>
#include <iostream>

// RAII Socket Descriptor 管理器
class SafeSocket {
public:
    explicit SafeSocket(int fd = -1) : fd_(fd) {}

    ~SafeSocket() {
        reset();
    }

    // 禁止 Copy，防止同一個 fd 被 double close
    SafeSocket(const SafeSocket&) = delete;
    SafeSocket& operator=(const SafeSocket&) = delete;

    // 允許 Move 轉移所有權
    SafeSocket(SafeSocket&& other) noexcept : fd_(other.fd_) {
        other.fd_ = -1;
    }
    SafeSocket& operator=(SafeSocket&& other) noexcept {
        if (this != &other) {
            reset();
            fd_ = other.fd_;
            other.fd_ = -1;
        }
        return *this;
    }

    int get() const { return fd_; }
    bool valid() const { return fd_ >= 0; }

    void reset(int new_fd = -1) {
        if (fd_ >= 0) {
            close(fd_);
        }
        fd_ = new_fd;
    }

private:
    int fd_;
};

// 確保完整送出所有 bytes (處理 TCP Partial Send)
inline bool send_all(int fd, const char* data, size_t length) {
    size_t total_sent = 0;
    while (total_sent < length) {
        ssize_t sent = send(fd, data + total_sent, length - total_sent, MSG_NOSIGNAL);
        if (sent < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (sent == 0) return false;
        total_sent += static_cast<size_t>(sent);
    }
    return true;
}

// TCP LF (0x0A) Framing 讀取器：解決 partial read (半筆) 與 coalescing (多筆黏包)
class LineReader {
public:
    explicit LineReader(size_t recv_chunk_size = 256)
        : chunk_size_(recv_chunk_size > 0 ? recv_chunk_size : 1) {}

    // 讀取直到遇到 '\n'，回傳狀態：1=成功讀到一筆(含'\n')，0=正常EOF且無殘留，-1=錯誤或殘留半筆遇EOF
    int read_line(int fd, std::string& out_line, std::string& error_reason) {
        while (true) {
            size_t lf_pos = buffer_.find('\n');
            if (lf_pos != std::string::npos) {
                out_line = buffer_.substr(0, lf_pos + 1);
                buffer_.erase(0, lf_pos + 1);
                return 1;
            }

            // 防護：避免惡意或損壞的無 LF 資料無限撐爆記憶體
            if (buffer_.size() > 4096) {
                error_reason = "FRAME_TOO_LONG_NO_LF";
                buffer_.clear();
                return -1;
            }

            std::vector<char> temp(chunk_size_);
            ssize_t bytes_read = recv(fd, temp.data(), temp.size(), 0);
            if (bytes_read < 0) {
                if (errno == EINTR) continue;
                error_reason = std::string("RECV_ERROR:") + std::strerror(errno);
                return -1;
            }
            if (bytes_read == 0) {
                if (buffer_.empty()) {
                    error_reason = "EOF_CLEAN";
                    return 0; // 對端正常關閉連線
                } else {
                    error_reason = "TRUNCATED_AT_EOF";
                    buffer_.clear();
                    return -1; // 讀到半筆卻遇到斷線 (EOF)
                }
            }
            buffer_.append(temp.data(), static_cast<size_t>(bytes_read));
        }
    }

private:
    size_t chunk_size_;
    std::string buffer_;
};

#endif // SAFE_SOCKET_HPP
