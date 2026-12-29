#pragma once

#include <array>
#include <bitset>
#include <cstddef>
#include <optional>

namespace project_j::escape {

// A bit is set only when the lane can be reached in time and is safe at impact.
// Bit 0 is left, 1 is center, 2 is right. The caller supplies the geometry.
inline constexpr std::size_t lanes = 3;
using Exits = std::bitset<lanes>;
using NextExits = std::array<Exits, lanes>;

struct Route {
    std::size_t via;
    std::size_t end;
};

// Keep the first landing as the second departure. A dead end only disqualifies
// this candidate. Return an actual path so the caller can check both legs.
[[nodiscard]] inline std::optional<Route> find_route(
        const Exits& first, const NextExits& second) noexcept {
    for (std::size_t via = 0; via < lanes; ++via) {
        if (!first[via]) continue;
        for (std::size_t end = 0; end < lanes; ++end)
            if (second[via][end]) return Route{via, end};
    }
    return std::nullopt;
}

} // namespace project_j::escape
