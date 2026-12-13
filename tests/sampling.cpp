#define AHC_VIS_TEST
#include PROBLEM_FILE
#include <cassert>

using namespace ahcvis;
using namespace ahcvis::detail;
static void same_grid(const ahcvis::detail::Grid &a, const ahcvis::detail::Grid &b, const GridDef &da, const GridDef &db) {
    assert(a.height == b.height && a.width == b.width && a.type() == b.type());
    if (!a.composite) { assert(a.cells == b.cells); return; }
    for (std::size_t r = 0; r < a.height; ++r)
        for (std::size_t c = 0; c < a.width; ++c) {
            assert(grid_text(a, da, r, c) == grid_text(b, db, r, c));
            assert(cell_value(a, da, r, c) == cell_value(b, db, r, c));
        }
}
int main(int argc, char **argv) {
    assert(argc == 3);
    Problem problem;
    CaseFiles files{"case", argv[1], argv[2]};
    Budget full_budget{0, 128 * 1024 * 1024};
    auto full = load_case(problem.config, files, problem, full_budget);
    assert(!full.failed && !full.frames.empty());
    for (std::size_t stride : {10U, 1000000U}) {
        problem.config.save_every = stride;
        Budget budget{0, 128 * 1024 * 1024};
        auto sampled = load_case(problem.config, files, problem, budget);
        assert(!sampled.failed && sampled.complete == full.complete);
        assert(sampled.evaluation.validity == full.evaluation.validity);
        assert(sampled.evaluation.score == full.evaluation.score);
        assert(sampled.evaluation.message == full.evaluation.message);
        assert(sampled.observations == full.observations);
        assert(sampled.timeline == full.timeline && sampled.static_scalars == full.static_scalars);
        assert(sampled.frames.front().source_index == 0);
        assert(sampled.frames.back().source_index == full.frames.back().source_index);
        for (const auto &f : sampled.frames) {
            const auto &original = full.frames.at(f.source_index);
            assert(f.action == original.action && f.scalars == original.scalars && f.score == original.score);
            assert(f.info.turn == original.info.turn && f.info.phase == original.info.phase && f.info.event == original.info.event);
            assert(f.markers.size() == original.markers.size());
            for (std::size_t i = 0; i < f.markers.size(); ++i) {
                const auto &a = f.markers[i], &b = original.markers[i];
                assert(a.grid.value == b.grid.value && a.row == b.row && a.col == b.col && a.text == b.text && a.style == b.style);
            }
            assert(sampled.grids.size() == full.grids.size());
            for (std::size_t g = 0; g < sampled.grids.size(); ++g) {
                const auto *a = grid_at(sampled, f, g), *b = grid_at(full, original, g);
                assert(a && b);
                same_grid(*a, *b, sampled.grids[g], full.grids[g]);
            }
        }
    }
    std::cout << "sampling: observations, retained states, annotations and evaluation agree\n";
}
