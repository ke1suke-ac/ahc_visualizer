#include "../../ahc_visualizer.hpp"
#include "lib.hpp"

struct Problem {
    // TODO 1: 表示する分析値。採点式は配布関数を再利用。
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId param_n = config.static_metric("n");
    ahcvis::StaticMetricId param_t = config.static_metric("t");
    ahcvis::MetricId difference = config.metric("diff");
    Problem() { config.grid_defaults.heatmap = true; }
    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        // TODO 2: 入出力と、ケース中に変わらない壁。
        const auto input = parse_input(ahcvis::read_all(in));
        rec.set_static(param_n, input.n);
        rec.set_static(param_t, input.ty);
        const auto parsed = parse_output(input, ahcvis::read_all(out));
        if (const auto *error = std::get_if<std::string>(&parsed))
            rec.reject(*error);
        const auto &output = std::get<Output>(parsed);
        rec.set_static_walls(ahcvis::WallGrid::from_down_right(input.hs, input.vs));
        auto [score, error, unused] = compute_score_details_observed(
            input, output.start, output.out, [&](const auto &board, const auto &p1, const auto &p2) {
                // TODO 3: 値域1..10000を16ビットで保存。元配列は変更しない。
                auto frame = rec.frame();
                frame.info({static_cast<std::int64_t>(rec.observation_count()), "", "", false});
                if (rec.observation_count()) {
                    const auto [exchange, d1, d2] = output.out[rec.observation_count() - 1];
                    frame.action(std::string(exchange ? "Swap; " : "Move; ") +
                                 "A=" + (d1 < 4 ? DIRS[d1] : '.') + " B=" + (d2 < 4 ? DIRS[d2] : '.'));
                } else
                    frame.action("Initial positions and shuffled board");
                frame.grid_as<std::uint16_t>(board);
                frame.marker(p1.first, p1.second, "A");
                frame.marker(p2.first, p2.second, "B");
                frame.set(difference, compute_diff(input, board));
                rec.push(std::move(frame));
            });
        static_cast<void>(unused);
        if (!error.empty())
            rec.reject(error);
        rec.finish(ahcvis::Evaluation::valid(score));
    }
};
#ifndef AHC_VIS_TEST
int main(int argc, char **argv) {
    Problem problem;
    return ahcvis::run(argc, argv, problem.config, std::ref(problem));
}
#endif
