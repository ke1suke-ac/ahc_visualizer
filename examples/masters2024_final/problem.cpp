#include "../../ahc_visualizer.hpp"
#include "lib.hpp"

struct Problem {
    // TODO 1: scalarのみ。描画用の座標変換は不要。
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId param_points = config.static_metric("points");
    ahcvis::StaticMetricId param_walls = config.static_metric("walls");
    ahcvis::StaticMetricId param_eps = config.static_metric("eps");
    ahcvis::StaticMetricId param_delta = config.static_metric("delta");
    ahcvis::MetricId x = config.metric("x"), y = config.metric("y");
    ahcvis::MetricId vx = config.metric("vx"), vy = config.metric("vy");
    ahcvis::MetricId visited = config.metric("visited"), best = config.metric("best");
    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        // TODO 2: compute_score側の未訪問判定まで含めて1回実行する。
        const auto input = parse_input(ahcvis::read_all(in));
        rec.set_static(param_points, input.ps.size());
        rec.set_static(param_walls, input.walls.size());
        rec.set_static(param_eps, input.eps);
        rec.set_static(param_delta, input.delta);
        const auto parsed = parse_output(input, ahcvis::read_all(out));
        if (!parsed)
            rec.reject(parsed.error());
        const auto [score, error] = compute_score_observed(input, parsed.value(), [&](const Sim &sim) {
            // TODO 3: 既存Simを読み取るだけ。query内の衝突returnも記録される。
            auto frame = rec.frame();
            frame.info({static_cast<std::int64_t>(sim.t), "", "", false});
            if (sim.t) {
                const auto [command, ax, ay] = parsed.value().out[sim.t - 1];
                frame.action(std::string(1, command) + " " + std::to_string(ax) + " " + std::to_string(ay));
            } else
                frame.action("Initial drone state");
            frame.set(x, sim.p.x);
            frame.set(y, sim.p.y);
            frame.set(vx, sim.v.x);
            frame.set(vy, sim.v.y);
            frame.set(visited, std::count(sim.visited.begin(), sim.visited.end(), true));
            frame.set(best, sim.score);
            frame.score(sim.crt_score);
            rec.push(std::move(frame));
        });
        rec.finish(error.empty() ? ahcvis::Evaluation::valid(score)
                                 : ahcvis::Evaluation::invalid(error, ahcvis::value_of(score)));
    }
};
#ifndef AHC_VIS_TEST
int main(int argc, char **argv) {
    Problem problem;
    return ahcvis::run(argc, argv, problem.config, std::ref(problem));
}
#endif
