#include "../../ahc_visualizer.hpp"
#include "lib.hpp"

struct Problem {
    // TODO 1: 表示する値。書式は省略できる。
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId param_N = config.static_metric("N");
    ahcvis::StaticMetricId param_M = config.static_metric("M");
    ahcvis::MetricId collected = config.metric("collected");
    ahcvis::MetricId remaining = config.metric("remaining");

    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        // TODO 2: 配布パーサ・採点関数への接続。
        const auto input = parse_input(ahcvis::read_all(in));
        rec.set_static(param_N, input.N);
        rec.set_static(param_M, input.M);
        const auto parsed = parse_output(input, ahcvis::read_all(out));
        if (parsed.is_err())
            rec.reject(parsed.unwrap_err());
        const auto [score, error, unused] = compute_score_details_observed(
            input, parsed.unwrap().out,
            [&](const auto &cells, const auto &position, std::size_t total, std::size_t count) {
                // TODO 3: 表示値の記録。scalarのみならgrid/markerの2行を削除。
                auto frame = rec.frame();
                frame.info({static_cast<std::int64_t>(rec.observation_count()), "", "", false});
                if (rec.observation_count()) {
                    const auto &action = parsed.unwrap().out[rec.observation_count() - 1];
                    constexpr std::array<const char *, 3> names{"Move", "Carry", "Roll"};
                    frame.action(std::string(names[static_cast<std::size_t>(action.type)]) + " " +
                                 static_cast<char>(DIR[action.direction]));
                } else
                    frame.action("Initial board; player starts at A");
                frame.grid(cells);
                frame.marker(position.first, position.second, "P");
                frame.set(collected, count);
                frame.set(remaining, total - count);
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
