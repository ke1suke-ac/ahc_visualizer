#include "../../ahc_visualizer.hpp"
#include "lib.hpp"

struct Problem {
    // TODO 1: 必要なscalarだけを登録する。
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId param_X = config.static_metric("X");
    ahcvis::StaticMetricId param_Y = config.static_metric("Y");
    ahcvis::StaticMetricId param_Z = config.static_metric("Z");
    ahcvis::MetricId time = config.metric("time", ahcvis::MetricFormat::fixed(2));
    ahcvis::MetricId sum = config.metric("sum");
    ahcvis::MetricId p1x = config.metric("p1x"), p1y = config.metric("p1y");
    ahcvis::MetricId q1x = config.metric("q1x"), q1y = config.metric("q1y");
    ahcvis::MetricId p2x = config.metric("p2x"), p2y = config.metric("p2y");
    ahcvis::MetricId q2x = config.metric("q2x"), q2y = config.metric("q2y");
    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        // TODO 2: 配布コードの幾何計算・更新順をそのまま利用。
        const auto input = parse_input(ahcvis::read_all(in));
        rec.set_static(param_X, input.X);
        rec.set_static(param_Y, input.Y);
        rec.set_static(param_Z, input.Z);
        const auto parsed = parse_output(input, ahcvis::read_all(out));
        if (const auto *error = std::get_if<std::string>(&parsed))
            rec.reject(*error);
        const auto [score, error, unused] = compute_score_details_observed(
            input, std::get<Output>(parsed).out,
            [&](double elapsed, std::size_t count, const auto &p1, const auto &q1, const auto &p2,
                const auto &q2) {
                // TODO 3: 座標値もscalarとして記録。
                auto frame = rec.frame();
                frame.info({static_cast<std::int64_t>(rec.observation_count()), "", "", false});
                frame.action(rec.observation_count() ? "Move both bags to the displayed endpoints"
                                                     : "Initial bag endpoints");
                frame.set(time, elapsed);
                frame.set(sum, count);
                frame.set(p1x, p1.first);
                frame.set(p1y, p1.second);
                frame.set(q1x, q1.first);
                frame.set(q1y, q1.second);
                frame.set(p2x, p2.first);
                frame.set(p2y, p2.second);
                frame.set(q2x, q2.first);
                frame.set(q2y, q2.second);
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
