#include "../examples/ahc034/lib.hpp"
#include "../examples/ahc050/lib.hpp"
#include <cassert>
#include <iostream>
#include <sstream>
int main() {
    std::istringstream in("2\n3 -3\n0 0\n"), out("+3\nR\n-3\n");
    int frames = 0;
    const auto score = dump_truck::simulate(in, out, [&](const auto &s, const auto &) {
        ++frames;
        if (frames == 4) {
            assert(s.cost == 109 && s.load == 0 && s.height[0][1] == 0);
        }
    });
    assert(frames == 4 && score == 55045872);
    for (const auto *bad : {"+", "+abc", "+999999999999999999999", "-4", "U"}) {
        std::istringstream bad_in("2\n3 -3\n0 0\n"), bad_out(bad);
        bool rejected = false;
        try {
            dump_truck::simulate(bad_in, bad_out, [](const auto &, const auto &) {});
        } catch (const dump_truck::RuleError &) {
            rejected = true;
        }
        assert(rejected);
    }
    // Exhaustively enumerated small board: expected survival 3/4, 1/2, 1/4, 0.
    std::istringstream ice_in("2 0\n..\n..\n"), ice_out("0 0\n0 1\n1 0\n1 1\n");
    std::vector<double> survival;
    double expected = 0;
    const auto ice_score = ice::simulate(ice_in, ice_out, [&](const auto &s) {
        survival.push_back(s.survival);
        expected = s.expected;
    });
    assert(survival.size() == 5);
    assert(std::abs(survival[1] - .75) < 1e-12);
    assert(std::abs(survival[2] - .5) < 1e-12);
    assert(std::abs(survival[3] - .25) < 1e-12);
    assert(survival[4] == 0 && std::abs(expected - 1.5) < 1e-12 && ice_score == 500000);
    std::cout << "AHC034/050 independent small-case checks passed\n";
}
