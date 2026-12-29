#pragma once

#include <algorithm>
#include <optional>

namespace project_j {

// One viewer and one candidate, after the active-combat filter.
// No sample means the viewer or this frame's filter results were unavailable.
struct Engagement {
    double distance_squared_cm;
    bool targeting_viewer;
    bool outgoing_contact;
    bool incoming_contact;
};

[[nodiscard]] constexpr float priority(
    float base, const std::optional<Engagement>& pair, bool enabled = true) noexcept
{
    if (!enabled || !pair) return base;
    const auto& p = *pair;
    if (p.targeting_viewer || p.outgoing_contact || p.incoming_contact)
        return std::max(base, 9.0f);

    // Floors do not stack. A higher existing owner or system score survives.
    if (p.distance_squared_cm <= 350.0 * 350.0) return std::max(base, 6.0f);
    if (p.distance_squared_cm <= 550.0 * 550.0) return std::max(base, 4.5f);
    return base;
}

} // namespace project_j
