#include "greedy.hpp"

int main(int argc, char **argv) {
    return samples::main(
        argc, argv, [](auto seed, auto variant, auto &out) { out << gen(seed, variant); },
        [](const auto &text, auto, auto &out) { ore_greedy::solve(parse_input(text), out); });
}
