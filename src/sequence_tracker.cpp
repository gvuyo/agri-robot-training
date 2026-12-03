#include "sequence_tracker.hpp"

namespace agri {
namespace protocol {

bool SequenceTracker::begin_run(
    const std::string& sender_id,
    const std::string& run_id
) {
    if (sender_id.empty() || run_id.empty()) {
        return false;
    }

    const RunKey key{sender_id, run_id};

    return received_sequences_.emplace(
        key,
        std::set<uint32_t>{}
    ).second;
}

bool SequenceTracker::end_run(
    const std::string& sender_id,
    const std::string& run_id
) {
    const RunKey key{sender_id, run_id};

    return received_sequences_.erase(key) > 0;
}

SequenceResult SequenceTracker::accept(
    const std::string& sender_id,
    const std::string& run_id,
    uint32_t sequence
) {
    const RunKey key{sender_id, run_id};

    auto run = received_sequences_.find(key);

    if (run == received_sequences_.end()) {
        return SequenceResult::UNKNOWN_RUN;
    }

    const bool inserted = run->second.insert(sequence).second;

    if (!inserted) {
        return SequenceResult::DUPLICATE;
    }

    return SequenceResult::ACCEPTED;
}

} // namespace protocol
} // namespace agri
