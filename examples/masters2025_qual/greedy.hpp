#pragma once
#include "lib.original.hpp"
#include "../support/sample_main.hpp"

namespace ore_greedy {
// Reachable ores first; when blocked, carry a frontier rock to a hole to clear a route.
inline void solve(const Input &input, std::ostream &out, int travel_weight = 1) {
    const int n = static_cast<int>(input.N);
    auto board = input.cs;
    std::vector<int> holes(input.M, -1);
    for (int r = 0; r < n; ++r)
        for (int c = 0; c < n; ++c) {
            const auto value = board[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)];
            if (value >= U'A' && value < U'A' + input.M)
                holes[static_cast<std::size_t>(value - U'A')] = r * n + c;
        }
    int position = holes[0], turns = 0;
    const auto cell = [&](int v) -> char32_t & {
        return board[static_cast<std::size_t>(v / n)][static_cast<std::size_t>(v % n)];
    };
    const std::array<int, 4> dr{-1, 1, 0, 0}, dc{0, 0, -1, 1};
    const auto emit = [&](int action, int direction) {
        if (++turns > 10000)
            throw std::runtime_error("turn budget");
        out << action << ' ' << static_cast<char>(DIR[static_cast<std::size_t>(direction)]) << '\n';
    };
    for (;;) {
        bool ores = false;
        for (const auto &row : board)
            for (auto v : row)
                ores |= ore_rolling_detail::is_ore(v);
        if (!ores)
            break;
        int best_cost = 1000000, best_item = -1;
        std::vector<int> best_path;
        for (std::size_t kind = 0; kind < holes.size(); ++kind) {
            std::vector<int> parent(static_cast<std::size_t>(n * n), -1), distance(parent.size(), 0);
            std::queue<int> q;
            q.push(holes[kind]);
            parent[static_cast<std::size_t>(holes[kind])] = holes[kind];
            while (!q.empty()) {
                int v = q.front();
                q.pop();
                for (int d = 0; d < 4; ++d) {
                    const int r = v / n + dr[static_cast<std::size_t>(d)],
                              c = v % n + dc[static_cast<std::size_t>(d)], w = r * n + c;
                    if (r < 0 || c < 0 || r >= n || c >= n || parent[static_cast<std::size_t>(w)] != -1)
                        continue;
                    if (cell(w) != U'.' && cell(w) != U'@' && cell(w) != U'a' + kind)
                        continue;
                    parent[static_cast<std::size_t>(w)] = v;
                    distance[static_cast<std::size_t>(w)] = distance[static_cast<std::size_t>(v)] + 1;
                    if (cell(w) == U'.') {
                        q.push(w);
                        continue;
                    }
                    const int cost =
                        travel_weight * (std::abs(position / n - r) + std::abs(position % n - c)) +
                        distance[static_cast<std::size_t>(w)] + (cell(w) == U'@' ? 10000 : 0);
                    if (cost < best_cost) {
                        best_cost = cost;
                        best_item = w;
                        best_path.clear();
                        for (int a = w; a != holes[kind]; a = parent[static_cast<std::size_t>(a)])
                            best_path.push_back(parent[static_cast<std::size_t>(a)]);
                    }
                }
            }
        }
        if (best_item < 0)
            throw std::runtime_error("no reachable ore or rock");
        while (position != best_item) {
            const int d = position / n != best_item / n ? (position / n > best_item / n ? 0 : 1)
                                                        : (position % n > best_item % n ? 2 : 3);
            emit(1, d);
            position += dr[static_cast<std::size_t>(d)] * n + dc[static_cast<std::size_t>(d)];
        }
        const auto item = cell(position);
        bool straight = !best_path.empty();
        const int step = best_path[0] - position;
        int previous = position;
        for (auto next : best_path) {
            straight &= next - previous == step;
            previous = next;
        }
        if (straight) {
            const int d = step == -n ? 0 : step == n ? 1 : step == -1 ? 2 : 3;
            emit(3, d);
            cell(position) = U'.'; // The clear straight path terminates at its matching hole.
        } else
            for (auto next : best_path) {
                const int delta = next - position, d = delta == -n ? 0 : delta == n ? 1 : delta == -1 ? 2 : 3;
                emit(2, d);
                cell(position) = U'.';
                position = next;
                if (cell(position) == U'.')
                    cell(position) = item;
            }
    }
}
} // namespace ore_greedy
