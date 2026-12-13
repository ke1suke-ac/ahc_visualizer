#pragma once
// Standalone reference model from the AHC034 statement (not an official
// conversion).
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <istream>
#include <stdexcept>
#include <string>
#include <vector>
namespace dump_truck {
struct RuleError : std::runtime_error {
    using std::runtime_error::runtime_error;
};
struct State {
    std::vector<std::vector<std::int64_t>> height;
    int row = 0, col = 0;
    std::int64_t load = 0, cost = 0, base = 0;
    std::int64_t score() const {
        std::int64_t diff = 0;
        for (const auto &line : height)
            for (auto h : line)
                if (h)
                    diff += 100 * std::abs(h) + 10000;
        return cost + diff == 0
                   ? 0
                   : std::llround(1e9 * static_cast<double>(base) / static_cast<double>(cost + diff));
    }
};
template <class Observer> std::int64_t simulate(std::istream &in, std::istream &out, Observer observe) {
    int n = 0;
    if (!(in >> n) || n < 1 || n > 100)
        throw RuleError("bad input size");
    State s;
    s.height.assign(static_cast<std::size_t>(n), std::vector<std::int64_t>(static_cast<std::size_t>(n)));
    for (auto &line : s.height)
        for (auto &h : line) {
            if (!(in >> h) || h < -100 || h > 100)
                throw RuleError("bad height");
            s.base += std::abs(h);
        }
    observe(s, std::string{});
    std::string action;
    std::size_t turns = 0;
    while (out >> action) {
        if (++turns > 100000)
            throw RuleError("too many turns");
        if (action[0] == '+' || action[0] == '-') {
            std::int64_t amount = 0;
            const auto [end, error] =
                std::from_chars(action.data() + 1, action.data() + action.size(), amount);
            if (error != std::errc{} || end != action.data() + action.size() || amount < 1 ||
                amount > 1000000)
                throw RuleError("invalid amount");
            if (action[0] == '-' && amount > s.load)
                throw RuleError("unload exceeds cargo");
            const auto delta = action[0] == '+' ? amount : -amount;
            s.height[static_cast<std::size_t>(s.row)][static_cast<std::size_t>(s.col)] -= delta;
            s.load += delta;
            s.cost += amount;
        } else {
            int r = s.row, c = s.col;
            if (action == "U")
                --r;
            else if (action == "D")
                ++r;
            else if (action == "L")
                --c;
            else if (action == "R")
                ++c;
            else
                throw RuleError("invalid move");
            if (r < 0 || c < 0 || r >= n || c >= n)
                throw RuleError("outside board");
            s.row = r;
            s.col = c;
            s.cost += 100 + s.load;
        }
        observe(s, action);
    }
    return s.score();
}
} // namespace dump_truck
