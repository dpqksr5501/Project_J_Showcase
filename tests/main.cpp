#include "engagement.hpp"
#include "rewards.hpp"
#include "target_grid.hpp"

#include <iostream>
#include <random>

namespace {
using namespace project_j;

void check(bool ok, const char* name) {
    if (!ok) throw std::runtime_error(name);
}

void check_priority() {
    const auto at = [](double cm) { return Engagement{cm * cm, false, false, false}; };
    check(priority(3, std::nullopt) == 3, "no viewer");
    check(priority(3, at(100), false) == 3, "toggle");
    check(priority(3, at(350)) == 6, "inner edge");
    check(priority(3, at(350.01)) == 4.5f, "outside inner edge");
    check(priority(3, at(550)) == 4.5f, "outer edge");
    check(priority(3, at(550.01)) == 3, "outside outer edge");
    auto a = at(100), b = at(600);
    a.incoming_contact = true;
    check(priority(3, a) == 9 && priority(3, b) == 3, "per-viewer isolation");
    b.targeting_viewer = true;
    check(priority(3, b) == 9, "targeting");
    b.targeting_viewer = false;
    b.outgoing_contact = true;
    check(priority(3, b) == 9, "outgoing");
    check(priority(12, a) == 12, "preserve higher score");
    std::cout << "PASS  engagement / viewer and distance boundaries\n";
}

void check_rewards() {
    Authority db{5, {}, {}};
    Reward earned{5, 10'499'999, false, 10};
    check(db.decide(1, earned) == Decision::grant, "current");
    db.receipts.emplace(1, earned);
    db.retired_at.emplace(5, 10'500'000);
    db.current = 6;

    check(db.decide(1, earned) == Decision::replay, "replay across transfer");
    check(db.decide(1, {5, 10'499'999, false, 20}) == Decision::conflict, "changed payload");
    check(db.decide(2, earned) == Decision::grant, "late but earned before handover");
    check(db.decide(3, {5, 10'500'000, false, 10}) == Decision::stale, "at cutoff");
    check(db.decide(4, {5, 10'500'001, false, 10}) == Decision::stale, "after cutoff");
    check(db.decide(5, {5, 10'000'000, true, 10}) == Decision::stale, "ambiguous second");
    check(db.decide(6, {5, 9'000'000, true, 10}) == Decision::grant, "whole second before");
    check(db.decide(7, {4, 1, false, 10}) == Decision::stale, "unknown epoch");
    check(db.decide(8, {7, 1, false, 10}) == Decision::stale, "future epoch");
    std::cout << "PASS  rewards / receipt, handover and timestamp precision\n";
}

std::vector<int> linear_hits(const std::vector<Target>& all, Point point, double radius, int team) {
    std::vector<int> ids;
    for (const auto& t : all) {
        auto p = t.position;
        if (team != t.team && std::hypot(p.x - point.x, p.y - point.y, p.z - point.z) <= radius)
            ids.push_back(t.id);
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

void check_grid() {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    TargetGrid grid(10, {{-1, 0, {}}, {7, 0, {0, 0, 5}}, {2, 0, {-3, -4, 0}},
                         {3, 0, {0, 0, 6}}, {5, 1, {}}, {6, 0, {nan, 0, 0}},
                         {8, 0, {1e15, 0, 0}}});
    const auto near = grid.query({}, 5, 1);
    check(!near.linear && near.ids == std::vector<int>{2, 7}, "3D inclusive boundary and team");
    const auto wide = grid.query({}, 1e6, 1);
    check(wide.linear && wide.visited == 5 && wide.ids == std::vector<int>{2, 3, 7}, "wide query");
    check(grid.query({1e15, 0, 0}, 0, 1).ids == std::vector<int>{8}, "extreme coordinate");
    bool rejected = false;
    try { TargetGrid duplicate(1, {{2, 0, {}}, {2, 1, {}}}); }
    catch (const std::invalid_argument&) { rejected = true; }
    check(rejected, "duplicate id");
    rejected = false;
    try { (void)grid.query({}, nan, 0); }
    catch (const std::invalid_argument&) { rejected = true; }
    check(rejected, "invalid radius");

    std::mt19937 rng(1729);
    std::uniform_int_distribution<int> coord(-300, 300);
    const auto sample = [&] { return Point{double(coord(rng)), double(coord(rng)), double(coord(rng))}; };
    for (int layout = 0; layout < 2; ++layout) {
        std::vector<Target> targets;
        for (int i = 511; i >= 0; --i)
            targets.push_back({i, i % 3, layout == 0 ? sample() : Point{1, 1, 1}});
        TargetGrid snapshot(25, targets);
        for (int i = 0; i < 128; ++i) {
            auto point = sample();
            const double radius = i * 4 + 0.25;
            const auto hits = snapshot.query(point, radius, i % 3);
            check(hits.ids == linear_hits(targets, point, radius, i % 3), "linear equivalence");
            check(hits.visited <= targets.size(), "visit count");
        }
    }
    std::cout << "PASS  grid / boundaries and 256 comparisons with linear search\n";
}
} // namespace

int main() {
    try {
        check_priority();
        check_rewards();
        check_grid();
    } catch (const std::exception& e) {
        std::cerr << "FAIL  " << e.what() << '\n';
        return 1;
    }
}
