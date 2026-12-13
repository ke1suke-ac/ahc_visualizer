#include "../../ahc_visualizer.hpp"
#include "lib.hpp"
struct Problem {
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId n = config.static_metric("箱の個数"), m = config.static_metric("山の個数");
    ahcvis::MetricId cost = config.metric("消費体力"), removed = config.metric("搬出済"),
                     tallest = config.metric("最大の山");
    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        ahcvis::GridId stacks{0}, initial{0}, vertical{0};
        try {
            const auto score =
                boxes::simulate(in, out, [&](const boxes::State &s, const std::string &phase, bool event) {
                    const auto rows = static_cast<std::size_t>(s.m), cols = static_cast<std::size_t>(s.n);
                    if (!s.turn) {
                        rec.set_static(n, s.n);
                        rec.set_static(m, s.m);
                        auto options =
                            ahcvis::padded_options<int>([](int value) { return std::to_string(value); });
                        options.cell_width = 4;
                        options.heatmap = true;
                        options.range = {1, s.n};
                        options.row_summaries = {ahcvis::Summary::count("箱の数")};
                        stacks = rec.add_grid("山ごとの箱（左が底）", options);
                        initial = rec.add_grid("初期配置", options);
                        options.row_summaries.clear();
                        options.col_summaries = {ahcvis::Summary::count("箱の数")};
                        vertical = rec.add_grid("山を縦に表示", options);
                        rec.set_static_grid(initial, ahcvis::padded_rows(s.stacks, rows, cols));
                    }
                    // Callback runs now, before the simulator changes s. Skip copies when sampled out.
                    rec.record({s.turn, phase, event ? "20個搬出" : "", s.next == s.n + 1}, [&](auto &frame) {
                        frame.grid(stacks, ahcvis::padded_rows(s.stacks, rows, cols));
                        frame.grid(vertical, ahcvis::padded_columns(s.stacks, cols, rows));
                        frame.set(cost, s.cost);
                        frame.set(removed, s.next - 1);
                        std::size_t peak = 0;
                        for (const auto &stack : s.stacks)
                            peak = std::max(peak, stack.size());
                        frame.set(tallest, peak);
                        frame.score(s.score());
                        frame.action("次に搬出する箱: " + std::to_string(s.next));
                    });
                });
            rec.finish(ahcvis::Evaluation::valid(score));
        } catch (const boxes::Invalid &e) {
            rec.reject(e.what());
        }
    }
};
#ifndef AHC_VIS_TEST
int main(int argc, char **argv) {
    Problem problem;
    return ahcvis::run(argc, argv, problem.config, std::ref(problem));
}
#endif
