#define AHC_VIS_TEST
#include PROBLEM_FILE
#include <cassert>

int main(int argc, char **argv) {
    assert(argc == 3);
    Problem p;
    ahcvis::detail::CaseData data;
    ahcvis::detail::Budget budget{0, 512 * 1024 * 1024};
    ahcvis::Recorder rec(p.config, data, budget);
    std::ifstream in(argv[1]), out(argv[2]);
    p(in, out, rec);
    assert(data.complete && data.evaluation.validity == ahcvis::Evaluation::Validity::Valid);
    assert(data.frames.size() > 100);
    const auto scalar = [&](const auto &frame, ahcvis::MetricId id) {
        return ahcvis::detail::number(frame.scalars[id.value]);
    };
    static_cast<void>(scalar);
    const auto &first = data.frames.front();
    const auto &last = data.frames.back();
    static_cast<void>(first);
    static_cast<void>(last);
    // 各サンプルの1通知は1操作（周期問題では共通時刻）に対応する。
    for (std::size_t t = 0; t < data.frames.size(); ++t)
        assert(data.frames[t].info.turn == static_cast<std::int64_t>(t));
#if EXAMPLE == 1
    assert(scalar(last, p.difference) < scalar(first, p.difference));
    assert(first.grids[0]->cells != last.grids[0]->cells);
#elif EXAMPLE == 2
    assert(scalar(last, p.visited) == 10);
    assert(scalar(last, p.best) > 0);
#elif EXAMPLE == 3
    assert(scalar(last, p.remaining) == 0);
    assert(scalar(last, p.collected) == scalar(first, p.remaining));
#elif EXAMPLE == 4
    std::ifstream source(argv[1]);
    std::size_t x = 0, y = 0, z = 0;
    source >> x >> y >> z;
    assert(scalar(last, p.sum) == static_cast<double>(x + y + z));
    assert(scalar(last, p.time) > 0);
#elif EXAMPLE == 5
    assert(data.timeline == ahcvis::TimelineKind::Windowed);
    assert(first.markers.size() < 400);
    assert(first.markers[0].row != data.frames[5].markers[0].row ||
           first.markers[0].col != data.frames[5].markers[0].col);
    assert(ahcvis::detail::number(data.static_scalars[p.covered.value]) == 400);
    assert(ahcvis::detail::number(data.static_scalars[p.robots.value]) ==
           static_cast<double>(first.markers.size()));
    assert(p.config.metrics.size() == 1);
#elif EXAMPLE == 6
    assert(scalar(last, p.mismatch) == 0);
    for (const auto *word : {"Paint", "Copy", "Clear"})
        assert(std::any_of(data.frames.begin(), data.frames.end(),
                           [&](const auto &frame) { return frame.action.starts_with(word); }));
#elif EXAMPLE == 7
    assert(scalar(last, p.cargo) == 0);
    const auto &grid = *last.grids[0];
    for (std::size_t r = 0; r < grid.height; ++r)
        for (std::size_t c = 0; c < grid.width; ++c)
            assert(ahcvis::detail::number(grid.at(r, c)) == 0);
#elif EXAMPLE == 8
    assert(scalar(last, p.survival) == 0);
    assert(scalar(last, p.expected) > 1000);
    const auto &grid = *last.grids[0];
    for (std::size_t r = 0; r < grid.height; ++r)
        for (std::size_t c = 0; c < grid.width; ++c)
            assert(ahcvis::detail::number(grid.at(r, c)) == '#');
#elif EXAMPLE == 9
    assert(data.grids.size() == 5 && data.grids[3].name == "column-visits");
    for (std::size_t t = 0; t < data.frames.size(); ++t) {
        const auto &frame = data.frames[t];
        const auto &visits = *frame.grids[1];
        const auto &columns = *frame.grids[3];
        assert(columns.height == 1 && columns.width == visits.width);
        double total = 0;
        for (std::size_t c = 0; c < columns.width; ++c) {
            double sum = 0;
            for (std::size_t r = 0; r < visits.height; ++r)
                sum += ahcvis::detail::number(visits.at(r, c));
            assert(ahcvis::detail::number(columns.at(0, c)) == sum);
            total += sum;
        }
        assert(total == static_cast<double>(t + 1));
        assert(frame.markers.size() >= 2 && frame.markers.size() <= 25);
        const auto &robot = frame.markers.front();
        assert(robot.text == "Robot" && frame.markers.back().text == "Start");
        for (const auto &marker : frame.markers)
            if (marker.text == ".")
                assert(marker.row != robot.row || marker.col != robot.col);
    }
    assert(first.markers.size() == 2);
    assert(ahcvis::detail::number(first.grids[3]->at(0, 0)) == 1);
    for (std::size_t c = 1; c < first.grids[3]->width; ++c)
        assert(ahcvis::detail::number(first.grids[3]->at(0, c)) == 0);
    assert(scalar(last, p.ratio) == 1);
#elif EXAMPLE == 10
    assert(data.grids.size() == 4 && data.grids[3].fixed);
    for (std::size_t t = 0; t < data.frames.size(); ++t) {
        const auto &frame = data.frames[t];
        const auto &grid = *frame.grids[0];
        const auto &columns = *frame.grids[1];
        const auto &logs = *frame.grids[2];
        int total = 0;
        for (std::size_t c = 0; c < grid.width; ++c) {
            int visits = 0, distinct = 0;
            for (std::size_t r = 0; r < grid.height; ++r) {
                const auto &cell = *static_cast<const Cell *>(grid.composite->at(r * grid.width + c));
                const auto &log = *static_cast<const VisitLog *>(logs.composite->at(r * grid.width + c));
                visits += cell.visits;
                distinct += cell.visits > 0 ? 1 : 0;
                assert(log.turns.size() == static_cast<std::size_t>(std::min(4, cell.visits)));
                assert(cell.last_turn == (log.turns.empty() ? -1 : log.turns.back()));
                assert(cell.last_turn <= static_cast<int>(t));
                if (cell.terrain == '#')
                    assert(cell.visits == 0);
                const auto &terrain =
                    *static_cast<const Terrain *>(data.grids[3].fixed->composite->at(r * grid.width + c));
                assert(terrain.first == cell.terrain);
                assert(terrain.second == (cell.terrain == '#' ? "blocked" : "open"));
            }
            const auto &column = *static_cast<const Column *>(columns.composite->at(c));
            assert(std::get<0>(column) == visits && std::get<1>(column) == distinct);
            total += visits;
        }
        assert(total == static_cast<int>(t + 1));
    }
#elif EXAMPLE == 11
    assert(data.grids.size() == 4 && data.grids[3].fixed);
    for (std::size_t t = 0; t < data.frames.size(); ++t) {
        const auto &frame = data.frames[t];
        const auto &g = *frame.grids[0];
        const auto &typed = *frame.grids[1];
        const auto &last_visit = *frame.grids[2];
        double total = 0;
        for (std::size_t r = 0; r < g.height; ++r) {
            double sum = 0, count = 0;
            for (std::size_t c = 0; c < g.width; ++c) {
                const auto n = ahcvis::detail::number(g.at(r, c));
                sum += n;
                count += n > 0 ? 1 : 0;
                const auto &cell = *static_cast<const Cell *>(typed.composite->at(r * g.width + c));
                assert(cell.visits == n);
            }
            assert(ahcvis::detail::number(g.row_summaries[r].value) == sum);
            assert(ahcvis::detail::number(typed.row_summaries[r].value) == sum);
            assert(ahcvis::detail::number(g.row_summaries[g.height + r].value) == count);
            assert(ahcvis::detail::number(last_visit.row_summaries[r].value) == count);
            total += sum;
        }
        assert(total == static_cast<double>(t + 1));
        for (std::size_t c = 0; c < g.width; ++c) {
            double sum = 0, peak = 0;
            for (std::size_t r = 0; r < g.height; ++r) {
                const auto n = ahcvis::detail::number(g.at(r, c));
                sum += n;
                peak = std::max(peak, n);
            }
            assert(ahcvis::detail::number(g.col_summaries[c].value) == sum);
            assert(ahcvis::detail::number(g.col_summaries[g.width + c].value) == peak);
        }
    }
#endif
    std::cout << "generated state verified\n";
}
