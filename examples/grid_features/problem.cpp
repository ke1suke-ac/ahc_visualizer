#include "../../ahc_visualizer.hpp"
#include "../../templates/lib.hpp"

// 表示機能を学ぶ例。移動は練習用libに任せ、訪問回数等を観測側で集計する。
struct Problem {
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId height = config.static_metric("H"), width = config.static_metric("W"),
                           cells = config.static_metric("walkable");
    ahcvis::MetricId step = config.metric("step"), row = config.metric("row", {}, false),
                     col = config.metric("col", {}, false);
    ahcvis::MetricId explored = config.metric("explored"),
                     ratio = config.metric("ratio", ahcvis::MetricFormat::fixed(4));
    Problem() { config.score_options.larger_is_better = false; }
    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        ahcvis::GridOptions terrain;
        terrain.palette['#'] = {8, 8};
        terrain.palette['.'] = {7, -1};
        const auto map = rec.add_grid("map", terrain);
        ahcvis::GridOptions heat;
        heat.heatmap = true;
        heat.range = std::pair{0.0, 8.0};
        heat.lines = true;
        heat.cell_width = 3;
        const auto visits = rec.add_grid("visits-frontier", heat);
        ahcvis::GridOptions offset;
        offset.heatmap = true;
        offset.zero_center = true;
        offset.cell_width = 6;
        offset.cell_height = 2;
        offset.formatter = [](ahcvis::Value value, std::size_t r, std::size_t c) {
            std::ostringstream s;
            s << std::fixed << std::setprecision(1) << std::get<double>(value) << '\n' << r << ',' << c;
            return s.str();
        };
        const auto field = rec.add_grid("signed-offset", offset);
        const auto columns = rec.add_grid("column-visits");
        const auto chars = rec.add_grid("char32");
        rec.set_static_grid(chars, std::vector<std::u32string>{U"AB→↑", U"01■□"});
        std::vector<std::uint32_t> counts, column_counts;
        std::vector<std::string> down, right;
        ahcvis::WallGrid walls;
        std::size_t walkable = 0;
        std::vector<std::pair<std::size_t, std::size_t>> trail;
        try {
            const auto score = practice::simulate_observed(in, out, [&](const auto &state) {
                const auto &board = state.board;
                const auto h = board.size(), w = board.front().size();
                if (rec.observation_count() == 0) {
                    // 入力の解析はlibに任せ、初期状態から不変データを一度だけ取得する。
                    for (const auto &line : board)
                        walkable += static_cast<std::size_t>(std::count(line.begin(), line.end(), '.'));
                    rec.set_static(height, h);
                    rec.set_static(width, w);
                    rec.set_static(cells, walkable);
                    rec.set_static_grid(map, board);
                    down.assign(h - 1, std::string(w, '0'));
                    right.assign(h, std::string(w - 1, '0'));
                    for (std::size_t y = 0; y < h; ++y)
                        for (std::size_t x = 0; x < w; ++x) {
                            if (y + 1 < h)
                                down[y][x] = board[y][x] == '#' || board[y + 1][x] == '#' ? '1' : '0';
                            if (x + 1 < w)
                                right[y][x] = board[y][x] == '#' || board[y][x + 1] == '#' ? '1' : '0';
                        }
                    walls = ahcvis::WallGrid::from_down_right(down, right);
                    rec.set_static_walls(map, walls);
                    counts.assign(h * w, 0);
                    column_counts.assign(w, 0);
                }
                const auto r = static_cast<std::size_t>(state.row), c = static_cast<std::size_t>(state.col);
                ++counts[r * w + c];
                ++column_counts[c]; // 初期位置も1回として、列ごとの訪問回数を集計。
                trail.emplace_back(r, c);
                if (trail.size() > 24)
                    trail.erase(trail.begin());
                auto visible_trail = trail;
                std::erase(visible_trail, std::pair{r, c});
                auto frame = rec.frame();
                frame.info({state.steps, "", "", false});
                frame.marker(map, r, c, "Robot", {15, 4});
                frame.path(map, visible_trail, ".", {6, -1});
                frame.marker(map, 0, 0, "Start", {10, -1}); // 開始位置では重複表示'*'を確認できる。
                frame.grid_as<std::uint16_t>(visits, ahcvis::GridView::from(counts, h, w));
                auto dynamic_down = down, dynamic_right = right;
                for (std::size_t y = 0; y < h; ++y)
                    for (std::size_t x = 0; x < w; ++x) {
                        if (y + 1 < h)
                            dynamic_down[y][x] =
                                (counts[y * w + x] > 0) != (counts[(y + 1) * w + x] > 0) ? '1' : '0';
                        if (x + 1 < w)
                            dynamic_right[y][x] =
                                (counts[y * w + x] > 0) != (counts[y * w + x + 1] > 0) ? '1' : '0';
                    }
                frame.walls(visits, walls | ahcvis::WallGrid::from_down_right(dynamic_down, dynamic_right));
                std::vector<std::vector<double>> values(h, std::vector<double>(w));
                for (std::size_t y = 0; y < h; ++y)
                    for (std::size_t x = 0; x < w; ++x)
                        values[y][x] = static_cast<double>(y) - static_cast<double>(r) +
                                       0.5 * (static_cast<double>(x) - static_cast<double>(c));
                frame.grid(field, values);
                const auto count = std::count_if(counts.begin(), counts.end(), [](auto n) { return n > 0; });
                frame.grid(columns, ahcvis::GridView::row(column_counts));
                frame.set(step, state.steps);
                frame.set(row, r);
                frame.set(col, c);
                frame.set(explored, count);
                frame.set(ratio, static_cast<double>(count) / static_cast<double>(walkable));
                frame.score(state.steps);
                frame.action(
                    "Greedy walk: trail + robot; visits-frontier borders are exploration annotations");
                rec.push(std::move(frame));
            });
            rec.finish(ahcvis::Evaluation::valid(score));
        } catch (const practice::Invalid &e) {
            rec.reject(e.what());
        }
    }
};
#ifndef AHC_VIS_TEST
int main(int argc, char **argv) {
    Problem p;
    return ahcvis::run(argc, argv, p.config, std::ref(p));
}
#endif
