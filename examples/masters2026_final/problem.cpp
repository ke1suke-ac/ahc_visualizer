#include "../../ahc_visualizer.hpp"
#include "lib.hpp"

struct Problem {
    // TODO 1: 表示設定。目標との比較はscalarにも出せる。
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId param_N = config.static_metric("N");
    ahcvis::StaticMetricId param_K = config.static_metric("K");
    ahcvis::StaticMetricId param_C = config.static_metric("C");
    ahcvis::MetricId mismatch = config.metric("mismatch");
    Problem() {
        for (int color = 0; color <= 15; ++color)
            config.grid_defaults.palette[color] = {color ? 15 : 8, color ? color : -1};
    }
    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        // TODO 2: 全レイヤーと固定の目標画像を登録。
        const auto input = parse_input(ahcvis::read_all(in));
        rec.set_static(param_N, input.N);
        rec.set_static(param_K, input.K);
        rec.set_static(param_C, input.C);
        const auto parsed = parse_output(input, ahcvis::read_all(out));
        if (const auto *error = std::get_if<std::string>(&parsed))
            rec.reject(*error);
        const auto &actions = std::get<Output>(parsed).out;
        std::vector<ahcvis::GridId> layers;
        for (std::size_t k = 0; k < input.K; ++k)
            layers.push_back(rec.add_grid("layer" + std::to_string(k)));
        const auto target = rec.add_grid("target");
        rec.set_static_grid(target, input.g);
        const auto [score, error, unused] =
            compute_score_details_observed(input, actions, [&](const auto &canvases) {
                // TODO 3: 更新後の盤面を渡す。paint/copy/clearは再実装しない。
                auto frame = rec.frame();
                frame.info({static_cast<std::int64_t>(rec.observation_count()), "", "", false});
                if (rec.observation_count()) {
                    const auto &action = actions[rec.observation_count() - 1].value;
                    if (const auto *p = std::get_if<Action::Paint>(&action))
                        frame.action("Paint layer=" + std::to_string(p->k) + " row=" + std::to_string(p->i) +
                                     " col=" + std::to_string(p->j) + " color=" + std::to_string(p->c));
                    else if (const auto *c = std::get_if<Action::Copy>(&action))
                        frame.action("Copy " + std::to_string(c->h) + " -> " + std::to_string(c->k) +
                                     " rotation=" + std::to_string(c->r) + " shift=" + std::to_string(c->di) +
                                     "," + std::to_string(c->dj));
                    else
                        frame.action("Clear layer=" + std::to_string(std::get<Action::Clear>(action).k));
                } else
                    frame.action("Empty canvases; target is the fixed reference grid");
                for (std::size_t k = 0; k < canvases.size(); ++k)
                    frame.grid_as<std::uint8_t>(layers[k], canvases[k]);
                std::size_t count = 0;
                for (std::size_t r = 0; r < input.N; ++r)
                    for (std::size_t c = 0; c < input.N; ++c)
                        count += canvases[0][r][c] != input.g[r][c];
                frame.set(mismatch, count);
                rec.push(std::move(frame));
            });
        static_cast<void>(unused);
        if (!error.empty() && rec.observation_count() != actions.size() + 1)
            rec.reject(error);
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
