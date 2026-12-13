#define AHC_VIS_TEST
#include PROBLEM_FILE
#include <cassert>
int main(int argc, char **argv) {
    if (argc != 3)
        return 2;
    Problem p;
    ahcvis::detail::CaseData data;
    ahcvis::detail::Budget budget{0, 1024 * 1024 * 512};
    ahcvis::Recorder rec(p.config, data, budget);
    std::ifstream in(argv[1]), out(argv[2]);
    p(in, out, rec);
    assert(data.complete && !data.frames.empty());
#if EXAMPLE == 1
    assert(data.frames.size() == 4);
    assert(ahcvis::detail::number(data.frames[0].grids[0]->at(0, 0)) == 1);
    assert(ahcvis::detail::number(data.frames[2].grids[0]->at(0, 1)) == 99);
    assert(data.frames[2].markers[0].row == 1);
#elif EXAMPLE == 2
    assert(data.frames.size() == 5);
    assert(ahcvis::detail::number(data.frames.back().scalars[p.x.value]) == 1500);
    assert(ahcvis::detail::number(data.frames.back().scalars[p.vx.value]) == 0);
#elif EXAMPLE == 3
    assert(data.frames.size() == 3);
    assert(ahcvis::detail::number(data.frames.back().scalars[p.collected.value]) == 1);
    assert(ahcvis::detail::number(data.frames.back().grids[0]->at(0, 1)) == U'.');
#elif EXAMPLE == 4
    assert(data.frames.size() == 2);
    assert(ahcvis::detail::number(data.frames.back().scalars[p.sum.value]) == 3);
    assert(ahcvis::detail::number(data.frames.back().scalars[p.time.value]) == 40);
#elif EXAMPLE == 5
    assert(data.frames.size() == 1001);
    for (std::size_t t = 0; t < data.frames.size(); ++t) {
        const auto &f = data.frames[t];
        assert(f.markers.size() == 400);
        assert(ahcvis::detail::number(f.grids[1]->at(0, 2)) == static_cast<double>(t % 4));
        assert(f.markers[399].row == 19 && f.markers[399].col == 19);
    }
    Trace trace;
    trace.states = {{0, 0, 0, 0}, {1, 0, 0, 0}, {2, 0, 0, 0}};
    trace.begin = 1;
    trace.period = 2;
    assert(trace.at(0).row == 0 && trace.at(3).row == 1 && trace.at(4).row == 2);
#elif EXAMPLE == 6
    assert(data.frames.size() == 5);
    assert(ahcvis::detail::number(data.frames[1].grids[1]->at(0, 0)) == 1);
    assert(ahcvis::detail::number(data.frames[2].grids[0]->at(0, 0)) == 1);
    assert(ahcvis::detail::number(data.frames.back().grids[1]->at(0, 0)) == 0);
    assert(ahcvis::detail::number(data.frames.back().scalars[p.mismatch.value]) == 0);
#endif
    std::cout << "recording state checks passed\n";
}
