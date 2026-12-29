#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>

namespace project_j {

enum class FollowUp { slash, turn };

// Each instance belongs to one immutable set of authored transitions.
// Times are seconds. Clip position advances at rate * elapsed game time.
struct Branch {
    FollowUp next;
    double earliest;
    double opens;
    double closes;
    double buffer;
};

class ComboBuffer {
    struct Pending { Branch branch; double deadline; };
    std::optional<Pending> pending_;
    std::uint64_t visit_;

public:
    explicit ComboBuffer(std::uint64_t visit) : visit_(visit) {}

    // Use a fresh visit even when the same animation is played twice.
    void enter(std::uint64_t visit) {
        visit_ = visit;
        pending_.reset();
    }

    // The caller maps input to a legal branch. This example models only the
    // queued path; direct transitions, costs and authorization stay outside.
    bool reserve(std::uint64_t visit, std::optional<Branch> choice,
                 double position, double rate, double now) {
        if (visit != visit_ || !choice) return false;
        const auto& b = *choice;
        if (!std::isfinite(position) || !std::isfinite(rate) || !std::isfinite(now)
            || !std::isfinite(b.earliest) || !std::isfinite(b.opens)
            || !std::isfinite(b.closes) || !std::isfinite(b.buffer)
            || b.earliest < 0 || b.earliest > b.opens || b.opens >= b.closes
            || b.buffer <= 0 || b.buffer > 1 || rate <= 0 || now < 0) return false;

        const auto start = std::max(b.earliest, b.opens - b.buffer * rate);
        if (position < start || position >= b.closes) return false;
        if (pending_ && pending_->branch.next == b.next
            && pending_->branch.opens == b.opens && now <= pending_->deadline)
            return true; // no deadline extension on repeated presses

        // A sampling allowance applies to game time only, never to the clip.
        pending_ = Pending{b, now + b.buffer + 0.050};
        return true;
    }

    [[nodiscard]] std::optional<FollowUp> take(
        std::uint64_t visit, double position, double now, bool window_active) {
        if (visit != visit_ || !pending_) return {};
        if (!std::isfinite(position) || !std::isfinite(now) || now < 0
            || position >= pending_->branch.closes || now > pending_->deadline) {
            pending_.reset();
            return {};
        }
        if (!window_active || position < pending_->branch.opens) return {};
        // Detach before the caller can synchronously start another attack.
        return std::exchange(pending_, std::nullopt)->branch.next;
    }
};

} // namespace project_j
