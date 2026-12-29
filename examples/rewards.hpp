#pragma once

#include <cstdint>
#include <map>

namespace project_j {

using Epoch = std::uint64_t;
using EventId = std::uint64_t;
using Micros = std::uint64_t;

struct Reward {
    Epoch epoch;
    Micros earned_us;   // server clock, truncated to whole seconds for legacy events
    bool legacy_seconds;
    unsigned xp;

    bool operator==(const Reward&) const = default;
};

enum class Decision { grant, replay, conflict, stale };

// A pure decision for one character. A caller holds the character lock and
// commits the grant and receipt together. This model does not persist either.
struct Authority {
    Epoch current;
    std::map<Epoch, Micros> retired_at;
    std::map<EventId, Reward> receipts;

    [[nodiscard]] Decision decide(EventId id, const Reward& reward) const {
        if (auto old = receipts.find(id); old != receipts.end())
            return old->second == reward ? Decision::replay : Decision::conflict;

        if (reward.epoch == current) return Decision::grant;
        const auto end = retired_at.find(reward.epoch);
        if (reward.epoch > current || end == retired_at.end()) return Decision::stale;

        // A legacy timestamp identifies an entire second. The bucket that
        // contains the handover cannot prove which side of it the event was on.
        constexpr Micros us_per_second = 1'000'000;
        const bool earlier = reward.legacy_seconds
            ? reward.earned_us / us_per_second < end->second / us_per_second
            : reward.earned_us < end->second;
        return earlier ? Decision::grant : Decision::stale;
    }
};

} // namespace project_j
