#include "../ahc_visualizer.hpp"
#include "lib.hpp"
struct Problem {
    // TODO 1: 表示したいscalarを登録。書式とラベルは省略可能。
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId height = config.static_metric("H"), width = config.static_metric("W");
    ahcvis::MetricId steps = config.metric("steps");
    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        // TODO 2: 配布コードのパーサ・採点入口に接続。
        try {
            const auto score = practice::simulate_observed(in, out, [&](const auto &state) {
                // TODO 3: 表示用のコピー。状態遷移は配布コードに任せる。
                // 入力をSim内部で読む場合は、最初の通知で固定値を登録する。
                if (rec.observation_count() == 0) {
                    rec.set_static(height, state.board.size());
                    rec.set_static(width, state.board.front().size());
                }
                auto frame = rec.frame();
                frame.info({state.steps, "", "", false});
                frame.grid(state.board);
                frame.marker(static_cast<std::size_t>(state.row), static_cast<std::size_t>(state.col), "P");
                frame.set(steps, state.steps);
                rec.push(std::move(frame));
            });
            rec.finish(ahcvis::Evaluation::valid(score));
        } catch (const practice::Invalid &error) {
            rec.reject(error.what());
        }
    }
};
int main(int argc, char **argv) {
    Problem problem;
    return ahcvis::run(argc, argv, problem.config, std::ref(problem));
}
