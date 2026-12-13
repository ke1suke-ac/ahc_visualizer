#include "../../ahc_visualizer.hpp"
#include "lib.hpp"

// この小さな補助型は、この問題の「過渡区間＋周期」の整形専用。
struct Trace {
    struct State {
        std::size_t row, col, direction, internal;
    };
    std::vector<State> states;
    std::size_t begin = 0, period = 0;
    const State &at(std::size_t time) const {
        if (time >= states.size())
            time = begin + (time - begin) % period;
        return states.at(time);
    }
};
struct Problem {
    // TODO 1: 無限動作の表示区間。採点はこの長さで打ち切らない。
    static constexpr std::size_t display_steps = 1000;
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId param_N = config.static_metric("N");
    ahcvis::StaticMetricId param_AK = config.static_metric("AK");
    ahcvis::StaticMetricId param_AM = config.static_metric("AM");
    ahcvis::StaticMetricId param_AW = config.static_metric("AW");
    ahcvis::MetricId time = config.metric("time");
    // ロボット数と全周期での被覆数は、表示時刻によらないケースの固定値。
    ahcvis::StaticMetricId robots = config.static_metric("robots"),
                           covered = config.static_metric("patrolled");
    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        // TODO 2: 配布コードのロボット別の解析を観測する。
        const auto input = parse_input(ahcvis::read_all(in));
        rec.set_static(param_N, input.N);
        rec.set_static(param_AK, input.AK);
        rec.set_static(param_AM, input.AM);
        rec.set_static(param_AW, input.AW);
        const auto parsed = parse_output(input, ahcvis::read_all(out));
        if (const auto *error = std::get_if<std::string>(&parsed))
            rec.reject(*error);
        const auto &output = std::get<Output>(parsed);
        std::vector<Trace> traces(output.robots.size());
        auto [score, error, details] = compute_score_details_observed(
            input, output,
            [&](std::size_t robot, std::size_t t, std::size_t row, std::size_t col, std::size_t direction,
                std::size_t internal, std::size_t seen) {
                rec.check_cancel();
                auto &trace = traces.at(robot);
                if (seen != std::numeric_limits<std::size_t>::max()) {
                    trace.begin = seen;
                    trace.period = t - seen;
                } else if (t <= display_steps)
                    trace.states.push_back({row, col, direction, internal});
            });
        rec.timeline(ahcvis::TimelineKind::Windowed);
        rec.set_static_grid(std::get<0>(details));
        rec.set_static_walls(ahcvis::WallGrid::from_down_right(input.wall_h, input.wall_v) |
                             ahcvis::WallGrid::from_down_right(output.wall_h, output.wall_v));
        const auto state_grid = rec.add_grid("robot-state"); // 列: row, col, direction, internal
        std::size_t count = 0;
        for (const auto &row : std::get<0>(details))
            count += static_cast<std::size_t>(std::count(row.begin(), row.end(), true));
        rec.set_static(robots, traces.size());
        rec.set_static(covered, count);
        // TODO 3: ロボット別の解析順ではなく、共通時刻の状態を記録。
        constexpr std::array<const char *, 4> arrows{"^", ">", "v", "<"};
        for (std::size_t t = 0; t <= display_steps; ++t) {
            auto frame = rec.frame();
            frame.info({static_cast<std::int64_t>(t), "", "", false});
            frame.action("Synchronized robot positions; base grid shows full-cycle coverage");
            std::vector<std::array<std::size_t, 4>> states;
            for (const auto &trace : traces) {
                const auto &state = trace.at(t);
                frame.marker(state.row, state.col, arrows[state.direction]);
                states.push_back({state.row, state.col, state.direction, state.internal});
            }
            frame.grid_as<std::uint16_t>(state_grid, states);
            frame.set(time, t);
            rec.push(std::move(frame));
        }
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
