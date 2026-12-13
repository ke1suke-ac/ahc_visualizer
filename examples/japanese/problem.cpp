#include "../../ahc_visualizer.hpp"
#include "../../templates/lib.hpp"
#include "../support/symbols.hpp"

struct Cell {
    bool wall = false;
    int visits = 0;
};
struct Problem {
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId height = config.static_metric("行数"), width = config.static_metric("列数");
    ahcvis::MetricId steps = config.metric("移動回数"), row = config.metric("現在行"),
                     col = config.metric("現在列"), visited = config.metric("訪問済セル数");

    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        const auto terrain = rec.add_grid("地形"); // char32_t: 1文字が1セル。既定の幅は2列。
        auto options = config.grid_defaults;
        options.cell_width = 6; // 全角なら3文字分。
        options.cell_height = 2;
        options.lines = true;
        options.set_cell_formatter<Cell>([](const Cell &cell) {
            return cell.wall ? std::string("壁") : "訪問\n" + std::to_string(cell.visits);
        });
        options.heatmap = true;
        options.range = std::pair{0.0, 8.0};
        options.set_cell_color_value<Cell>([](const Cell &cell) { return cell.visits; });
        const auto counts = rec.add_grid("訪問回数", options);

        samples::add_symbol_grids(rec);
        std::vector<std::vector<Cell>> cells;
        int distinct = 0;
        try {
            const auto score = practice::simulate_observed(in, out, [&](const practice::State &state) {
                if (cells.empty()) {
                    const auto h = state.board.size(), w = state.board.front().size();
                    rec.set_static(height, h);
                    rec.set_static(width, w);
                    cells.assign(h, std::vector<Cell>(w));
                    std::vector<std::u32string> board(h, std::u32string(w, U'道'));
                    for (std::size_t r = 0; r < h; ++r)
                        for (std::size_t c = 0; c < w; ++c) {
                            cells[r][c].wall = state.board[r][c] == '#';
                            if (cells[r][c].wall)
                                board[r][c] = U'壁';
                        }
                    rec.set_static_grid(terrain, board);
                }
                const auto r = static_cast<std::size_t>(state.row), c = static_cast<std::size_t>(state.col);
                if (cells[r][c].visits++ == 0)
                    ++distinct;
                auto frame = rec.frame();
                frame.info({state.steps, "", "", false});
                frame.set(steps, state.steps);
                frame.set(row, state.row);
                frame.set(col, state.col);
                frame.set(visited, distinct);
                frame.grid(counts, cells);
                frame.marker(terrain, r, c, "人");
                frame.marker(counts, r, c, "現在地");
                frame.action("移動 " + std::to_string(state.steps) + " 手目：盤面を探索中");
                rec.push(std::move(frame));
            });
            auto evaluation = ahcvis::Evaluation::valid(score);
            evaluation.message = "探索完了";
            rec.finish(std::move(evaluation));
        } catch (const practice::Invalid &error) {
            rec.reject("操作エラー：" + std::string(error.what()));
        }
    }
};

#ifndef AHC_VIS_TEST
int main(int argc, char **argv) {
    Problem problem;
    return ahcvis::run(argc, argv, problem.config, std::ref(problem));
}
#endif
