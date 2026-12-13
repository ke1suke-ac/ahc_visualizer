#include "lib.original.hpp"
#include "../support/sample_main.hpp"

// Greedy set cover using horizontal / vertical corridors. Each robot bounces forever.
void solve(const Input &input, std::ostream &out) {
    struct Corridor {
        std::size_t row, col, dir;
        std::vector<std::size_t> cells;
    };
    std::vector<Corridor> candidates;
    for (std::size_t r = 0; r < input.N; ++r)
        for (std::size_t c = 0; c < input.N; ++c)
            for (std::size_t d : {std::size_t{1}, std::size_t{2}}) {
                if (!has_wall(input.wall_v, input.wall_h, r, c, (d + 2) % 4))
                    continue;
                Corridor line{r, c, d, {r * input.N + c}};
                auto i = r, j = c;
                while (!has_wall(input.wall_v, input.wall_h, i, j, d)) {
                    i += DIJ[d].first;
                    j += DIJ[d].second;
                    line.cells.push_back(i * input.N + j);
                }
                candidates.push_back(std::move(line));
            }
    std::vector<bool> covered(input.N * input.N, false);
    std::vector<Corridor> chosen;
    while (std::count(covered.begin(), covered.end(), true) != static_cast<std::ptrdiff_t>(covered.size())) {
        std::size_t best = 0, gain = 0;
        for (std::size_t i = 0; i < candidates.size(); ++i) {
            std::size_t count = 0;
            for (auto cell : candidates[i].cells)
                count += !covered[cell];
            if (count > gain) {
                gain = count;
                best = i;
            }
        }
        if (!gain)
            throw std::runtime_error("uncovered cell");
        chosen.push_back(candidates[best]);
        for (auto cell : candidates[best].cells)
            covered[cell] = true;
    }
    out << chosen.size() << '\n';
    for (const auto &line : chosen)
        out << "2 " << line.row << ' ' << line.col << ' ' << DIR[line.dir] << "\nF 0 R 1\nR 0 R 0\n";
    for (std::size_t r = 0; r < input.N; ++r)
        out << std::string(input.N - 1, '0') << '\n';
    for (std::size_t r = 0; r + 1 < input.N; ++r)
        out << std::string(input.N, '0') << '\n';
}
int main(int argc, char **argv) {
    return samples::main(
        argc, argv, [](auto seed, auto variant, auto &out) { out << gen(seed, variant); },
        [](const auto &text, auto, auto &out) { solve(parse_input(text), out); });
}
