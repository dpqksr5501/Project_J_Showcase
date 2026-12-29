#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

namespace project_j {

struct Point { double x, y, z; };
struct Target { int id, team; Point position; };
struct Hits {
    std::vector<int> ids;
    std::size_t visited = 0;
    bool linear = false;
};

// The broad phase bins XY. The final radius test still uses XYZ.
// Each cell owns two indices, never a separate growable list of targets.
class TargetGrid {
    using Cell = std::pair<std::int32_t, std::int32_t>;
    static constexpr std::size_t none = std::numeric_limits<std::size_t>::max();
    struct Chain { std::size_t first = none, last = none; };

    double size_;
    std::vector<Target> targets_;
    std::map<Cell, Chain> cells_;
    std::vector<std::size_t> next_, outside_;

    static bool finite(Point p) {
        return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
    }

    std::optional<Cell> cell(double x, double y) const {
        const auto ix = std::floor(x / size_), iy = std::floor(y / size_);
        using Limit = std::numeric_limits<std::int32_t>;
        if (!(ix >= Limit::min() && ix <= Limit::max() &&
              iy >= Limit::min() && iy <= Limit::max())) return std::nullopt;
        return Cell{static_cast<std::int32_t>(ix), static_cast<std::int32_t>(iy)};
    }

public:
    TargetGrid(double cell_size, std::vector<Target> input)
        : size_(cell_size), targets_(std::move(input))
    {
        if (!std::isfinite(size_) || size_ <= 0) throw std::invalid_argument("cell size");
        std::set<int> ids;
        next_.reserve(targets_.size());
        std::size_t kept = 0;
        for (const auto& t : targets_) {
            if (t.id < 0 || t.team < 0 || !finite(t.position)) continue;
            if (!ids.insert(t.id).second) throw std::invalid_argument("duplicate id");
            const auto i = kept++;
            targets_[i] = t;
            next_.push_back(none);
            const auto xy = cell(t.position.x, t.position.y);
            if (!xy) {
                outside_.push_back(i);
                continue;
            }
            auto& chain = cells_[*xy];
            if (chain.last == none) chain.first = i;
            else next_[chain.last] = i;
            chain.last = i;
        }
        targets_.resize(kept);
    }

    [[nodiscard]] Hits query(Point origin, double radius, int excluded_team) const {
        if (!finite(origin) || !std::isfinite(radius) || radius < 0 || radius > 1e9)
            throw std::invalid_argument("query bounds");

        Hits out;
        const auto visit = [&](std::size_t i) {
            ++out.visited;
            const auto& t = targets_[i];
            if (t.team == excluded_team) return;
            const auto& p = t.position;
            const double x = p.x - origin.x, y = p.y - origin.y, z = p.z - origin.z;
            if (x*x + y*y + z*z <= radius*radius) out.ids.push_back(t.id);
        };
        const auto lo = cell(origin.x - radius, origin.y - radius);
        const auto hi = cell(origin.x + radius, origin.y + radius);
        constexpr std::int64_t budget = 4096;
        const auto within_budget = [&] {
            if (!lo || !hi) return false;
            const auto w = std::int64_t(hi->first) - lo->first + 1;
            const auto h = std::int64_t(hi->second) - lo->second + 1;
            return w > 0 && h > 0 && w <= budget && h <= budget / w;
        };

        if (!within_budget()) {
            out.linear = true;
            for (std::size_t i = 0; i < targets_.size(); ++i) visit(i);
        } else {
            for (std::int64_t x = lo->first; x <= hi->first; ++x) {
                for (std::int64_t y = lo->second; y <= hi->second; ++y) {
                    auto it = cells_.find({static_cast<std::int32_t>(x), static_cast<std::int32_t>(y)});
                    if (it == cells_.end()) continue;
                    for (auto i = it->second.first; i != none; i = next_[i]) visit(i);
                }
            }
            for (auto i : outside_) visit(i);
        }
        if (!std::is_sorted(out.ids.begin(), out.ids.end()))
            std::sort(out.ids.begin(), out.ids.end());
        return out;
    }
};

} // namespace project_j
