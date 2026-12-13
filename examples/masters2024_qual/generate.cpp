#include "lib.original.hpp"
#include "../support/sample_main.hpp"

// Sample promising exchanges, then route both players along shortest paths.
void solve(const Input &input, std::uint64_t seed, std::ostream &out) {
    samples::Random rng(seed);
    auto board = input.a;
    const auto n = input.n, count = n * n;
    std::size_t p = 0, q = count - 1, turn = 0;
    const auto limit = std::min<std::size_t>(4 * count, 1600);
    out << p / n << ' ' << p % n << ' ' << q / n << ' ' << q % n << '\n';
    const auto value = [&](std::size_t a) -> auto & { return board[a / n][a % n]; };
    const auto neighbours = [&](std::size_t v) {
        std::vector<std::pair<std::size_t, std::size_t>> result;
        for (std::size_t d = 0; d < 4; ++d)
            if (can_move(n, input.hs, input.vs, v / n, v % n, d))
                result.emplace_back((v / n + DIJ[d].first) * n + v % n + DIJ[d].second, d);
        return result;
    };
    const auto local = [&](std::size_t v) {
        std::int64_t sum = 0;
        for (const auto &[w, d] : neighbours(v)) {
            static_cast<void>(d);
            const std::int64_t diff = value(v) - value(w);
            sum += diff * diff;
        }
        return sum;
    };
    const auto bfs = [&](std::size_t start) {
        std::vector<int> distance(count, -1), direction(count, -1);
        std::vector<std::size_t> parent(count, count);
        std::queue<std::size_t> queue;
        queue.push(start);
        distance[start] = 0;
        while (!queue.empty()) {
            const auto v = queue.front();
            queue.pop();
            for (const auto &[w, d] : neighbours(v))
                if (distance[w] < 0) {
                    distance[w] = distance[v] + 1;
                    direction[w] = static_cast<int>(d);
                    parent[w] = v;
                    queue.push(w);
                }
        }
        return std::tuple{distance, parent, direction};
    };
    while (turn < limit) {
        const auto [dp, pp, ap] = bfs(p);
        const auto [dq, pq, aq] = bfs(q);
        double best = 0;
        std::size_t a = count, b = count;
        for (int attempt = 0; attempt < 300; ++attempt) {
            const auto x = rng.below(count), y = rng.below(count);
            if (x == y || dp[x] < 0 || dq[y] < 0)
                continue;
            const auto steps = static_cast<std::size_t>(std::max(dp[x], dq[y])) + 1;
            if (steps > limit - turn)
                continue;
            const auto before = local(x) + local(y);
            std::swap(value(x), value(y));
            const auto delta = before - local(x) - local(y);
            std::swap(value(x), value(y));
            const double merit = static_cast<double>(delta) / static_cast<double>(steps);
            if (merit > best) {
                best = merit;
                a = x;
                b = y;
            }
        }
        if (a == count)
            break;
        const auto path = [&](std::size_t start, std::size_t target, const auto &parent,
                              const auto &actions) {
            std::vector<std::size_t> result;
            for (auto v = target; v != start; v = parent[v])
                result.push_back(static_cast<std::size_t>(actions[v]));
            std::reverse(result.begin(), result.end());
            return result;
        };
        const auto first = path(p, a, pp, ap), second = path(q, b, pq, aq);
        for (std::size_t i = 0; i < std::max(first.size(), second.size()); ++i) {
            out << "0 " << (i < first.size() ? DIRS[first[i]] : '.') << ' '
                << (i < second.size() ? DIRS[second[i]] : '.') << '\n';
            ++turn;
        }
        p = a;
        q = b;
        std::swap(value(p), value(q));
        out << "1 . .\n";
        ++turn;
    }
}
int main(int argc, char **argv) {
    return samples::main(
        argc, argv, [](auto seed, auto, auto &out) { out << gen(seed); },
        [](const auto &text, auto seed, auto &out) { solve(parse_input(text), seed, out); });
}
