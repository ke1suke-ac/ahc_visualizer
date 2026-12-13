#include "../../ahc_visualizer.hpp"
#include "lib.hpp"
struct Problem {
    // TODO 1: 確率・期待値を小数表示。
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId size = config.static_metric("N");
    ahcvis::MetricId survival = config.metric("survival", ahcvis::MetricFormat::fixed(6));
    ahcvis::MetricId expected = config.metric("expected", ahcvis::MetricFormat::fixed(3));
    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        ahcvis::GridOptions heat;
        heat.heatmap = true;
        heat.format = ahcvis::MetricFormat::fixed(4);
        const auto board = rec.add_grid("rocks"), probability = rec.add_grid("probability", heat);
        // TODO 2: 確率更新を1回実行。乱数による1本の経路を生成しない。
        try {
            const auto score = ice::simulate(in, out, [&](const ice::State &state) {
                // TODO 3: 文字盤面＋数値盤面を登録。
                if (rec.observation_count() == 0)
                    rec.set_static(size, state.board.size());
                auto frame = rec.frame();
                frame.info({static_cast<std::int64_t>(rec.observation_count()), "", "", false});
                frame.action(rec.observation_count()
                                 ? "Robot probability moved; next selected cell turned into a rock"
                                 : "Uniform initial probability on empty cells");
                frame.grid(board, state.board);
                frame.grid(probability, state.probability);
                frame.set(survival, state.survival);
                frame.set(expected, state.expected);
                rec.push(std::move(frame));
            });
            rec.finish(ahcvis::Evaluation::valid(score));
        } catch (const ice::RuleError &error) {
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
