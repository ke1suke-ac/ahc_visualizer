#include "../../ahc_visualizer.hpp"
#include "lib.hpp"
struct Problem {
    // TODO 1: 表示設定。
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId size = config.static_metric("N");
    ahcvis::MetricId cargo = config.metric("cargo"), cost = config.metric("cost");
    Problem() {
        config.grid_defaults.heatmap = true;
        config.grid_defaults.zero_center = true;
        config.grid_defaults.row_summaries = {ahcvis::Summary::sum("土量合計")};
        config.grid_defaults.col_summaries = {ahcvis::Summary::sum("土量合計")};
    }
    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        // TODO 2: シミュレータを1回呼ぶ。
        try {
            const auto score =
                dump_truck::simulate(in, out, [&](const dump_truck::State &state, const std::string &action) {
                    // TODO 3: 状態をそのまま渡す。
                    if (rec.observation_count() == 0)
                        rec.set_static(size, state.height.size());
                    auto frame = rec.frame();
                    frame.info({static_cast<std::int64_t>(rec.observation_count()), "", "", false});
                    frame.grid(state.height);
                    frame.marker(static_cast<std::size_t>(state.row), static_cast<std::size_t>(state.col),
                                 "T");
                    frame.set(cargo, state.load);
                    frame.set(cost, state.cost);
                    frame.score(state.score());
                    frame.action(action);
                    rec.push(std::move(frame));
                });
            rec.finish(ahcvis::Evaluation::valid(score));
        } catch (const dump_truck::RuleError &error) {
            rec.reject(error.what());
        }
    }
};
#ifndef AHC_VIS_TEST
int main(int argc, char **argv) {
    Problem p;
    return ahcvis::run(argc, argv, p.config, std::ref(p));
}
#endif
