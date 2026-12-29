#include "combo.hpp"
#include "engagement.hpp"
#include "escape.hpp"
#include "rewards.hpp"
#include "target_grid.hpp"

#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>

namespace {
using namespace project_j;

void check(bool ok, const char* name) {
    if (!ok) throw std::runtime_error(name);
}

void check_escape() {
    using namespace project_j::escape;
    constexpr std::size_t left = 0, center = 1, right = 2;
    const Exits first{0b101}; // Center pulse. Either side can be reached.
    NextExits second{};
    second[center].set(center); // A player still at center would be safe.

    // The incorrect independent checks pass even though neither exit works.
    const bool independent = first.any() && second[center].any();
    check(independent && !find_route(first, second), "disconnected safe points");
    second[right].set(center);
    const auto route = find_route(first, second);
    check(route && route->via == right && route->end == center, "try another exit");
    check(!find_route(Exits{}.set(left), second), "only a dead end is open");
    check(!find_route(Exits{}, second), "first pulse blocks every exit");
    check(find_route(Exits{}.set(center), second).has_value(), "safe to stay");

    // Independent oracle: union the destinations reachable via any first exit.
    // All 3 first-pulse bits and all 9 second-pulse bits vary independently.
    for (unsigned bits = 0; bits < (1u << 12); ++bits) {
        const Exits starts{bits};
        const NextExits next{Exits{bits >> 3}, Exits{bits >> 6}, Exits{bits >> 9}};
        Exits destinations;
        for (std::size_t lane = 0; lane < lanes; ++lane)
            if (starts[lane]) destinations |= next[lane];
        const auto answer = find_route(starts, next);
        check(answer.has_value() == destinations.any(), "reachability mismatch");
        if (answer) {
            check(answer->via < lanes && answer->end < lanes, "invalid lane");
            check(starts[answer->via] && next[answer->via][answer->end], "broken route");
        }
    }
    std::cout << "PASS  escape / disconnected trap, alternative exit and 4096 layouts\n";
}

void check_combo() {
    // Synthetic clip positions (s). The two choices share one pending slot.
    constexpr Branch a{FollowUp::slash, .50, .875, 1.00, .125};
    constexpr Branch b{FollowUp::turn,  .50, .9375, 1.00, .125};
    ComboBuffer combo{1};

    check(!combo.reserve(1, a, .749, 1, 0), "press too early");
    check(combo.reserve(1, a, .750, 1, 0), "first valid sample");
    check(!combo.take(1, .874, .124, true), "wait for motion");
    check(!combo.take(1, .875, .125, false), "wait for window");
    check(combo.take(1, .875, .125, true) == a.next, "open edge");
    check(!combo.take(1, .876, .126, true), "consume once");

    combo.enter(2);
    check(combo.reserve(2, a, .75, 1, 0), "reserve once");
    check(combo.reserve(2, a, .76, 1, .10), "repeat while stalled");
    check(!combo.take(2, .875, .18, true), "taps cannot renew the deadline");
    check(!combo.take(2, .91, .20, true), "expired command removed");

    combo.enter(3);
    check(combo.reserve(3, a, .80, 1, 0), "initial branch");
    check(combo.reserve(3, b, .82, 1, .02), "replace with legal branch");
    check(!combo.reserve(3, std::nullopt, .84, 1, .04), "ignore unrelated key");
    check(!combo.take(3, .88, .08, true), "new branch opens later");
    check(combo.take(3, .94, .14, true) == b.next, "last legal choice");

    combo.enter(4);
    check(!combo.reserve(4, a, .625, 1, 0), "normal speed");
    check(combo.reserve(4, a, .625, 2, 0), "twice the advance at 2x");
    check(!combo.take(4, 1.0, .15, true), "close edge is excluded");
    check(!combo.reserve(4, a, 1.0, 2, .15), "cannot queue at closing");
    check(!combo.reserve(4, a, .49, 4, .2), "respect authored floor");
    check(!combo.reserve(4, a, .80, 0, .2), "paused montage");
    check(!combo.reserve(4, a, .80, 1, std::numeric_limits<double>::quiet_NaN()),
          "reject invalid clock");

    check(combo.reserve(4, a, .80, 1, 1), "pending before cancellation");
    combo.enter(5);
    check(!combo.take(5, .90, 1.10, true), "nothing crosses visits");
    check(combo.reserve(5, b, .85, 1, 1.11), "new visit");
    check(!combo.reserve(4, a, .86, 1, 1.12), "old input ignored");
    check(!combo.take(4, 1.00, 2, true), "old callback cannot clear new input");
    check(combo.take(5, .94, 1.20, true) == b.next, "new reservation preserved");
    std::cout << "PASS  combo / rate, timing, replacement, expiry and visit identity\n";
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
        check_escape();
        check_combo();
        check_priority();
        check_rewards();
        check_grid();
    } catch (const std::exception& e) {
        std::cerr << "FAIL  " << e.what() << '\n';
        return 1;
    }
}
