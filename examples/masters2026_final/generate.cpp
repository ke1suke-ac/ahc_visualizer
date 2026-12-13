#include "lib.original.hpp"
#include "../support/sample_main.hpp"

// Reuse profitable single-colour line stamps; paint the unmatched cells directly.
void solve(const Input &input, std::ostream &out) {
    struct Placement {
        std::size_t row, col, rotation;
    };
    auto painted = mat(false, input.N, input.N);
    std::size_t batch = 0;
    for (;;) {
        int best_gain = 0;
        std::size_t color = 0, length = 0;
        std::vector<Placement> best;
        for (std::size_t c = 1; c <= input.C; ++c)
            for (std::size_t len = 2; len <= 8; ++len) {
                auto used = painted;
                std::vector<Placement> matches;
                for (std::size_t rot = 0; rot < 2; ++rot)
                    for (std::size_t r = 0; r < input.N; ++r)
                        for (std::size_t col = 0; col < input.N; ++col) {
                            if ((rot == 0 ? col : r) + len > input.N)
                                continue;
                            bool ok = true;
                            for (std::size_t k = 0; k < len; ++k) {
                                const auto rr = r + (rot ? k : 0), cc = col + (rot ? 0 : k);
                                ok &= !used[rr][cc] && input.g[rr][cc] == c;
                            }
                            if (!ok)
                                continue;
                            matches.push_back({r, col, rot});
                            for (std::size_t k = 0; k < len; ++k)
                                used[r + (rot ? k : 0)][col + (rot ? 0 : k)] = true;
                        }
                const int gain = static_cast<int>(matches.size() * (len - 1)) - static_cast<int>(len) - 1;
                if (gain > best_gain) {
                    best_gain = gain;
                    color = c;
                    length = len;
                    best = std::move(matches);
                }
            }
        if (best_gain <= 0)
            break;
        const auto layer = 1 + (batch++ % (input.K - 1));
        auto stamp = mat(std::size_t{0}, input.N, input.N);
        for (std::size_t j = 0; j < length; ++j) {
            out << "0 " << layer << " 0 " << j << ' ' << color << '\n';
            stamp[0][j] = color;
        }
        for (const auto &p : best) {
            const auto [min_i, max_i, min_j, max_j] = bb(rot(stamp, p.rotation));
            static_cast<void>(max_i);
            static_cast<void>(max_j);
            out << "1 0 " << layer << ' ' << p.rotation << ' '
                << static_cast<int>(p.row) - static_cast<int>(min_i) << ' '
                << static_cast<int>(p.col) - static_cast<int>(min_j) << '\n';
            for (std::size_t k = 0; k < length; ++k)
                painted[p.row + (p.rotation ? k : 0)][p.col + (p.rotation ? 0 : k)] = true;
        }
        out << "2 " << layer << '\n';
    }
    for (std::size_t r = 0; r < input.N; ++r)
        for (std::size_t c = 0; c < input.N; ++c)
            if (input.g[r][c] && !painted[r][c])
                out << "0 0 " << r << ' ' << c << ' ' << input.g[r][c] << '\n';
}
int main(int argc, char **argv) {
    return samples::main(
        argc, argv, [](auto seed, auto, auto &out) { out << gen(seed); },
        [](const auto &text, auto, auto &out) { solve(parse_input(text), out); });
}
