#include "../../ahc_visualizer.hpp"
#include "../../templates/lib.hpp"

struct Cell {
    char terrain = '.';
    int visits = 0;
    int last_turn = -1;
};
struct VisitLog {
    std::vector<int> turns;
};
using Column = std::tuple<int, int>; // visits, distinct visited cells in this column
using Terrain = std::pair<char, std::string>;

struct Problem {
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId height = config.static_metric("H"), width = config.static_metric("W");
    ahcvis::MetricId steps = config.metric("steps");

    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        auto options = config.grid_defaults;
        options.cell_width = 10;
        options.cell_height = 2;
        options.set_cell_formatter<Cell>([](const Cell &cell) {
            if (cell.terrain == '#')
                return std::string("#\nblocked");
            return "n=" + std::to_string(cell.visits) + "\nlast=" + std::to_string(cell.last_turn);
        });
        options.heatmap = true;
        options.range = std::pair{0.0, 8.0};
        options.set_cell_color_value<Cell>([](const Cell &cell) { return cell.visits; });
        const auto cells_id = rec.add_grid("cells", options);

        auto column_options = config.grid_defaults;
        column_options.cell_height = 2;
        column_options.set_cell_formatter<Column>([](const Column &column) {
            return "n=" + std::to_string(std::get<0>(column)) +
                   "\ncells=" + std::to_string(std::get<1>(column));
        });
        const auto columns_id = rec.add_grid("column-tuples", column_options);

        auto log_options = config.grid_defaults;
        log_options.cell_width = 14;
        log_options.set_cell_formatter<VisitLog>([](const VisitLog &log) {
            std::string text;
            for (int turn : log.turns) {
                if (!text.empty())
                    text += ',';
                text += std::to_string(turn);
            }
            return text.empty() ? "-" : text;
        });
        log_options.set_cell_extra_bytes<VisitLog>(
            [](const VisitLog &log) { return ahcvis::dynamic_bytes(log.turns); });
        const auto logs_id = rec.add_grid("recent-visits", log_options);

        auto terrain_options = config.grid_defaults;
        terrain_options.cell_height = 2;
        terrain_options.set_cell_formatter<Terrain>(
            [](const Terrain &cell) { return std::string(1, cell.first) + "\n" + cell.second; });
        const auto terrain_id = rec.add_grid("static-pairs", terrain_options);

        std::vector<std::vector<Cell>> cells;
        std::vector<std::vector<VisitLog>> logs;
        std::vector<Column> columns;
        try {
            const auto score = practice::simulate_observed(in, out, [&](const practice::State &state) {
                if (cells.empty()) {
                    const auto h = state.board.size(), w = state.board.front().size();
                    rec.set_static(height, h);
                    rec.set_static(width, w);
                    cells.assign(h, std::vector<Cell>(w));
                    logs.assign(h, std::vector<VisitLog>(w));
                    columns.resize(w);
                    std::vector<std::vector<Terrain>> terrain(h, std::vector<Terrain>(w));
                    for (std::size_t r = 0; r < h; ++r)
                        for (std::size_t c = 0; c < w; ++c) {
                            cells[r][c].terrain = state.board[r][c];
                            terrain[r][c] = {state.board[r][c],
                                             state.board[r][c] == '#' ? "blocked" : "open"};
                        }
                    rec.set_static_grid(terrain_id, terrain);
                }
                const auto r = static_cast<std::size_t>(state.row), c = static_cast<std::size_t>(state.col);
                auto &cell = cells[r][c];
                ++std::get<0>(columns[c]);
                if (cell.visits == 0)
                    ++std::get<1>(columns[c]);
                ++cell.visits;
                cell.last_turn = state.steps;
                auto &recent = logs[r][c].turns;
                recent.push_back(state.steps);
                if (recent.size() > 4)
                    recent.erase(recent.begin());
                auto frame = rec.frame();
                frame.info({state.steps, "", "", false});
                frame.set(steps, state.steps);
                frame.grid(cells_id, cells);
                frame.grid(columns_id, ahcvis::GridView::row(columns));
                frame.grid(logs_id, logs);
                frame.marker(cells_id, r, c, "P");
                frame.marker(terrain_id, r, c, "P");
                frame.action("Cell: visits/last turn; tuple: column totals; log: last 4 visit turns");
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
    Problem problem;
    return ahcvis::run(argc, argv, problem.config, std::ref(problem));
}
#endif
