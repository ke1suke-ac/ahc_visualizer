#include "lib.original.hpp"
#include "../support/sample_main.hpp"

// Nearest-neighbour routing. Both hands coincide, so each swept region is a segment.
void solve(const Input &input, std::ostream &out) {
    Point one{0, 0}, two{1000000, 1000000};
    std::vector<bool> done(input.ps.size(), false);
    const auto emit = [&] {
        out << one.first << ' ' << one.second << ' ' << one.first << ' ' << one.second << ' ' << two.first
            << ' ' << two.second << ' ' << two.first << ' ' << two.second << '\n';
    };
    emit();
    for (std::size_t turn = 0; turn < input.X + input.Y; ++turn) {
        bool moved = false;
        for (int who = 0; who < 2; ++who) {
            auto &p = who == 0 ? one : two;
            const auto begin = who == 0 ? 0 : input.X, end = who == 0 ? input.X : input.X + input.Y;
            auto chosen = end;
            std::int64_t best = std::numeric_limits<std::int64_t>::max();
            for (std::size_t i = begin; i < end; ++i)
                if (!done[i] && dist2(p, input.ps[i]) < best) {
                    // Do not collect another type or recyclable waste on the way.
                    bool safe = true;
                    for (std::size_t j = 0; j < input.ps.size(); ++j)
                        if (!done[j] && (j < begin || j >= end) && contains(input.ps[j], p, p, input.ps[i]))
                            safe = false;
                    if (safe) {
                        best = dist2(p, input.ps[i]);
                        chosen = i;
                    }
                }
            if (chosen < end) {
                for (std::size_t j = begin; j < end; ++j)
                    if (contains(input.ps[j], p, p, input.ps[chosen]))
                        done[j] = true;
                p = input.ps[chosen];
                moved = true;
            }
        }
        if (!moved)
            break;
        emit();
    }
    if (std::count(done.begin(), done.begin() + static_cast<std::ptrdiff_t>(input.X + input.Y), true) !=
        static_cast<std::ptrdiff_t>(input.X + input.Y))
        throw std::runtime_error("routing stalled");
}
int main(int argc, char **argv) {
    return samples::main(
        argc, argv, [](auto seed, auto variant, auto &out) { out << gen(seed, variant); },
        [](const auto &text, auto, auto &out) { solve(parse_input(text), out); });
}
