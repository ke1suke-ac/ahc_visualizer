#include "../masters2025_qual/greedy.hpp"

int main(int argc, char **argv) {
    return samples::main(
        argc, argv, [](auto seed, auto variant, auto &out) { out << gen(seed, variant); },
        [](const auto &text, auto mode, auto &out) {
            if (mode > 1)
                throw std::invalid_argument("solve mode: 0=balanced greedy (A), 1=travel-first greedy (B)");
            ore_greedy::solve(parse_input(text), out, mode == 0 ? 1 : 3);
        });
}
