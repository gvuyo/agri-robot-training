#ifndef TELEMETRY_RECORD_HPP
#define TELEMETRY_RECORD_HPP

#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <cmath>
#include <cstdint>

constexpr size_t W2_RECORD_SIZE = 128;

struct TelemetryRecord {
    std::string tractor_id = "tractor01";
    int64_t sequence_number = 0;
    int64_t source_mono_ns = 0;
    double speed_mps = 0.0;
    double heading_deg = 0.0;
    int engine_rpm = 0;
    int pto_rpm = 0;
};

struct ParseResult {
    bool is_valid = false;
    std::string status = "INVALID"; // "OK" or "INVALID"
    std::string reason = "";
    TelemetryRecord record;
};

// 取得本機 monotonic clock 時戳 (nanoseconds)
inline int64_t get_monotonic_ns() {
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();
}

// 根據 seq_id 產生合法的模擬農機數值
inline TelemetryRecord generate_simulated_record(int64_t seq) {
    TelemetryRecord rec;
    rec.tractor_id = "tractor01";
    rec.sequence_number = seq;
    rec.source_mono_ns = get_monotonic_ns();
    rec.speed_mps = 5.0 + (seq % 15) * 0.5;
    rec.heading_deg = static_cast<double>((seq * 15) % 360);
    rec.engine_rpm = 1800 + static_cast<int>((seq % 10) * 50);
    rec.pto_rpm = 540 + static_cast<int>((seq % 5) * 10);
    return rec;
}

// 序列化為固定 128 bytes (含結尾 LF 0x0A)，自動計算填充字元 'X'
inline bool serialize_record_128(const TelemetryRecord& rec, std::string& out_payload) {
    std::ostringstream oss;
    oss << rec.tractor_id << ","
        << rec.sequence_number << ","
        << rec.source_mono_ns << ","
        << std::fixed << std::setprecision(2) << rec.speed_mps << ","
        << std::fixed << std::setprecision(1) << rec.heading_deg << ","
        << rec.engine_rpm << ","
        << rec.pto_rpm << ",";

    std::string prefix = oss.str();
    if (prefix.size() + 1 > W2_RECORD_SIZE) {
        return false;
    }

    size_t pad_len = W2_RECORD_SIZE - prefix.size() - 1;
    out_payload = prefix + std::string(pad_len, 'X') + "\n";
    return out_payload.size() == W2_RECORD_SIZE;
}

// 嚴格解析並驗證 128-byte 紀錄
inline ParseResult parse_and_validate_record(const std::string& raw) {
    ParseResult res;
    if (raw.size() != W2_RECORD_SIZE) {
        res.reason = "BAD_LENGTH(" + std::to_string(raw.size()) + ")";
        return res;
    }
    if (raw.back() != '\n') {
        res.reason = "MISSING_LF";
        return res;
    }

    std::string body = raw.substr(0, raw.size() - 1);
    std::vector<std::string> fields;
    std::stringstream ss(body);
    std::string item;
    while (std::getline(ss, item, ',')) {
        fields.push_back(item);
    }
    if (!body.empty() && body.back() == ',') {
        fields.push_back("");
    }

    if (fields.size() != 8) {
        res.reason = "BAD_FIELD_COUNT(" + std::to_string(fields.size()) + ")";
        return res;
    }

    try {
        res.record.tractor_id = fields[0];
        if (res.record.tractor_id.empty()) {
            res.reason = "EMPTY_TRACTOR_ID";
            return res;
        }

        size_t idx = 0;
        res.record.sequence_number = std::stoll(fields[1], &idx);
        if (idx != fields[1].size() || res.record.sequence_number < 0) {
            res.reason = "INVALID_SEQ";
            return res;
        }

        res.record.source_mono_ns = std::stoll(fields[2], &idx);
        if (idx != fields[2].size() || res.record.source_mono_ns < 0) {
            res.reason = "INVALID_MONO_NS";
            return res;
        }

        res.record.speed_mps = std::stod(fields[3], &idx);
        if (idx != fields[3].size() || std::isnan(res.record.speed_mps) ||
            res.record.speed_mps < 0.0 || res.record.speed_mps > 30.0) {
            res.reason = "SPEED_OUT_OF_RANGE";
            return res;
        }

        res.record.heading_deg = std::stod(fields[4], &idx);
        if (idx != fields[4].size() || std::isnan(res.record.heading_deg) ||
            res.record.heading_deg < 0.0 || res.record.heading_deg >= 360.0) {
            res.reason = "HEADING_OUT_OF_RANGE";
            return res;
        }

        res.record.engine_rpm = std::stoi(fields[5], &idx);
        if (idx != fields[5].size() || res.record.engine_rpm < 0 || res.record.engine_rpm > 8000) {
            res.reason = "ENGINE_RPM_OUT_OF_RANGE";
            return res;
        }

        res.record.pto_rpm = std::stoi(fields[6], &idx);
        if (idx != fields[6].size() || res.record.pto_rpm < 0 || res.record.pto_rpm > 2000) {
            res.reason = "PTO_RPM_OUT_OF_RANGE";
            return res;
        }

        for (char c : fields[7]) {
            if (c != 'X') {
                res.reason = "INVALID_PADDING_CHAR";
                return res;
            }
        }
    } catch (...) {
        res.reason = "NUMBER_PARSE_EXCEPTION";
        return res;
    }

    res.is_valid = true;
    res.status = "OK";
    res.reason = "NONE";
    return res;
}

#endif // TELEMETRY_RECORD_HPP
