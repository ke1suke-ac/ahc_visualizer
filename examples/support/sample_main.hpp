#pragma once
// Data generation / baseline solvers only. The visualizer does not depend on this file.
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <queue>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace samples {
class Random {
    std::uint64_t state_;

  public:
    explicit Random(std::uint64_t seed) : state_(seed) {}
    std::uint64_t next() {
        auto x = (state_ += 0x9e3779b97f4a7c15ULL);
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
        return x ^ (x >> 31);
    }
    std::size_t below(std::size_t n) { return static_cast<std::size_t>(next() % n); }
};
inline std::uint64_t seed(std::string_view text) {
    std::uint64_t result = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), result);
    if (error != std::errc{} || end != text.data() + text.size())
        throw std::invalid_argument("bad seed");
    return result;
}
template <class Generate, class Solve> int main(int argc, char **argv, Generate generate, Solve solve) {
    try {
        if (argc < 2)
            throw std::invalid_argument("usage: sample gen SEED [A|B|C] | sample solve [SEED] < in > out");
        const auto value = argc > 2 ? seed(argv[2]) : 0;
        if (std::string_view(argv[1]) == "gen") {
            generate(value, argc > 3 ? std::string_view(argv[3]) : std::string_view("A"), std::cout);
        } else if (std::string_view(argv[1]) == "solve") {
            std::ostringstream buffer;
            buffer << std::cin.rdbuf();
            solve(buffer.str(), value, std::cout);
        } else
            throw std::invalid_argument("unknown mode");
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
} // namespace samples
