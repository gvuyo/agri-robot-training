#ifndef AGRI_SEQUENCE_TRACKER_HPP
#define AGRI_SEQUENCE_TRACKER_HPP

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>

namespace agri {
namespace protocol {

enum class SequenceResult {
    ACCEPTED,
    DUPLICATE,
    UNKNOWN_RUN
};

class SequenceTracker {
public:
    using RunKey = std::pair<std::string, std::string>;

    // Register a new sender/run context.
    // An existing context cannot be registered twice.
    bool begin_run(
        const std::string& sender_id,
        const std::string& run_id
    );

    // Remove a sender/run context.
    bool end_run(
        const std::string& sender_id,
        const std::string& run_id
    );

    // Accept a sequence only once within a sender/run.
    SequenceResult accept(
        const std::string& sender_id,
        const std::string& run_id,
        uint32_t sequence
    );

private:
    std::map<RunKey, std::set<uint32_t>> received_sequences_;
};

} // namespace protocol
} // namespace agri

#endif
