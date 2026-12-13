#include "../../ahc_visualizer.hpp"
#include "../../templates/lib.hpp"

// grid_featuresと同じ生成迷路・貪欲な全探索経路。集計の設定だけを参考にできる例。
struct Cell {
    int visits = 0;
    bool wall = false;
};
struct Problem {
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId height = config.static_metric("H"), width = config.static_metric("W");
    ahcvis::MetricId steps = config.metric("steps");
    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        using ahcvis::Summary;
        ahcvis::GridOptions counts;
        counts.heatmap = true;
        counts.cell_width = 3;
        counts.row_summaries = {Summary::sum("訪問合計"),
                                Summary::count_if<int>("訪問済", [](int n) { return n > 0; })};
        counts.col_summaries = {Summary::sum("合計"), Summary::max("最大")};
        counts.row_summary_width = 8;
        counts.summaries_in_cards = true;
        const auto numeric = rec.add_grid("訪問回数", counts);

        ahcvis::GridOptions composite;
        composite.set_cell_formatter<Cell>(
            [](const Cell &c) { return c.wall ? "#" : std::to_string(c.visits); });
        composite.row_summaries = {Summary::sum<Cell>("合計", [](const Cell &c) { return c.visits; }),
                                   Summary::count_if<Cell>("壁", [](const Cell &c) { return c.wall; })};
        composite.col_summaries = {Summary::mean<Cell>(
            "平均",
            [](const Cell &c) -> std::optional<int> {
                if (c.wall)
                    return {}; // 壁は平均の分母からも除外。
                return c.visits;
            },
            ahcvis::MetricFormat::fixed(2))};
        const auto typed = rec.add_grid("構造体：壁を除いた平均", composite);

        auto last_options = ahcvis::padded_options<int>([](int turn) { return std::to_string(turn); });
        last_options.row_summaries = {Summary::count("訪問済"), Summary::max("最新")};
        last_options.col_summaries = {Summary::count("訪問済")};
        last_options.reverse_rows = true;
        const auto last = rec.add_grid("最終訪問ターン：下が0行目", last_options);

        ahcvis::GridOptions terrain;
        terrain.row_summaries = {Summary::count_if<char>("壁", [](char c) { return c == '#'; })};
        terrain.col_summaries = terrain.row_summaries;
        const auto fixed = rec.add_grid("静的地形", terrain);
        std::vector<std::vector<int>> visits;
        std::vector<std::vector<Cell>> cells;
        std::vector<std::vector<std::optional<int>>> last_visit;
        try {
            const auto score = practice::simulate_observed(in, out, [&](const practice::State &state) {
                if (state.steps == 0) {
                    const auto h = state.board.size(), w = state.board[0].size();
                    rec.set_static(height, h);
                    rec.set_static(width, w);
                    visits.assign(h, std::vector<int>(w));
                    cells.assign(h, std::vector<Cell>(w));
                    last_visit.assign(h, std::vector<std::optional<int>>(w));
                    for (std::size_t r = 0; r < h; ++r)
                        for (std::size_t c = 0; c < w; ++c)
                            cells[r][c].wall = state.board[r][c] == '#';
                    rec.set_static_grid(fixed, state.board);
                }
                const auto r = static_cast<std::size_t>(state.row), c = static_cast<std::size_t>(state.col);
                ++visits[r][c];
                ++cells[r][c].visits;
                last_visit[r][c] = state.steps;
                auto frame = rec.frame();
                frame.grid(numeric, visits);
                frame.grid(typed, cells);
                frame.grid(last, last_visit);
                for (const auto id : {numeric, typed, last, fixed})
                    frame.marker(id, r, c, "R");
                frame.set(steps, state.steps);
                frame.score(state.steps);
                frame.info({state.steps, state.steps == 0 ? "初期" : "移動後", "", false});
                rec.push(std::move(frame));
            });
            rec.finish(ahcvis::Evaluation::valid(score));
        } catch (const practice::Invalid &error) {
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
