#include "../ahc_visualizer.hpp"
#include <cassert>

using namespace ahcvis;
using namespace ahcvis::detail;
static int checks = 0;
#define CHECK(condition)                                                                                     \
    do {                                                                                                     \
        ++checks;                                                                                            \
        if (!(condition))                                                                                    \
            throw std::runtime_error(#condition);                                                            \
    } while (false)
template <class F> void error_contains(std::string_view message, F fn) {
    try {
        fn();
    } catch (const std::exception &e) {
        CHECK(std::string(e.what()).find(message) != std::string::npos);
        return;
    }
    throw std::runtime_error("expected error: " + std::string(message));
}
// Deliberately no operator== or conversion operators.
struct Cell {
    int owner;
    double cost;
    std::string name;
    std::vector<int> items;
};
struct Other {
    int owner;
};

int main() {
    AppConfig config;
    Budget budget{0, 16 * 1024 * 1024};
    std::vector<CaseData> cases(1);
    cases[0].name = "composite.txt";
    Recorder rec(config, cases[0], budget);
    int calls = 0;
    GridOptions options;
    options.cell_height = 2;
    options.lines = true;
    options.heatmap = true; // No numeric accessor: no implicit color.
    options.palette[7] = {15, 1};
    options.set_cell_formatter<Cell>([&calls](const Cell &cell, std::size_t row, std::size_t col) {
        ++calls;
        return cell.name + ":" + std::to_string(cell.owner) + "\n" + std::to_string(row) + "," +
               std::to_string(col) + " items=" + std::to_string(cell.items.size());
    });
    options.set_cell_extra_bytes<Cell>(
        [](const Cell &cell) { return dynamic_bytes(cell.name) + dynamic_bytes(cell.items); });
    const auto id = rec.add_grid("cells", options);
    // Modifying the original options must not alter the registered callbacks.
    options.set_cell_formatter<Cell>([](const Cell &) { return "changed options"; });
    std::vector<std::vector<Cell>> board{{{7, 1.0, "Start", {10, 20}}, {8, 2.0, "Target", {}}}};
    for (int t = 0; t < 3; ++t) {
        auto frame = rec.frame();
        if (t == 1)
            board[0][0].cost = 9.0; // Non-displayed field: not highlighted.
        if (t == 2)
            board[0][0].items.push_back(30);
        frame.grid(id, board);
        frame.marker(id, 0, 1, "P");
        frame.walls(id, WallGrid::from_down_right(std::vector<std::string>{}, std::vector<std::string>{"1"}));
        rec.push(std::move(frame));
    }
    rec.finish(Evaluation::valid(123));
    CHECK(calls == 0); // Records actual Cell objects, not only preformatted strings.
    board[0][0].name = "mutated";
    board[0][0].items.clear();
    const auto &data = cases[0];
    const auto &def = data.grids[0];
    const auto &first = *data.frames[0].grids[0];
    const auto &middle = *data.frames[1].grids[0];
    const auto &last = *data.frames[2].grids[0];
    CHECK(first.type() == typeid(Cell) && !first.characters());
    CHECK(static_cast<const Cell *>(first.composite->at(0))->cost == 1.0);
    CHECK(static_cast<const Cell *>(last.composite->at(0))->cost == 9.0);
    CHECK(grid_text(first, def, 0, 0) == "Start:7\n0,0 items=2");
    CHECK(grid_text(last, def, 0, 0) == "Start:7\n0,0 items=3");
    CHECK(!cell_changed(middle, first, def, 0, 0));
    CHECK(cell_changed(last, middle, def, 0, 0));
    CHECK(cell_style(last, def, 0, 0) == Style{});
    CHECK(first.bytes() >= 2 * sizeof(Cell) + 2 * sizeof(int));
    finalize_layout(cases, Options{});
    CHECK(def.display_width == 10);
    Application app(config, cases);
    CHECK(app.view().frame == 2 && app.render(100, 30).plain().find("Start:7") != std::string::npos);
    for (int key : {'i', '0', ' ', '0', '\n'})
        app.key(key);
    auto screen = app.render(100, 30).plain();
    CHECK(screen.find("formatted:") != std::string::npos && screen.find("0,0 items=3") != std::string::npos);
    app.key(ahcvis::detail::Escape);
    app.key(Home);
    app.key('x');
    CHECK(app.view().frame == 0);
    app.key('\t');
    app.key('v');
    CHECK(app.render(100, 30).plain().find("Start:7") != std::string::npos);

    // Tuple/pair, automatic owned-memory accounting, static storage, one-row and flat views.
    using Tuple = std::tuple<std::string, std::vector<int>>;
    GridOptions tuple_options;
    tuple_options.set_cell_formatter<Tuple>(
        [](const Tuple &t) { return std::get<0>(t) + "=" + std::to_string(std::get<1>(t).at(0)); });
    tuple_options.set_cell_color_value<Tuple>([](const Tuple &t) { return std::get<1>(t).at(0); });
    tuple_options.heatmap = true;
    tuple_options.palette[42] = {15, 4};
    CaseData fixed;
    Recorder fixed_rec(config, fixed, budget);
    const auto tuple_id = fixed_rec.add_grid("tuple", tuple_options);
    {
        std::vector<Tuple> tuples{{"answer", {42, 43}}, {"other", {-10}}};
        fixed_rec.set_static_grid(tuple_id, GridView::from(std::span<const Tuple>(tuples), 1, 2));
        tuples[0] = Tuple{"gone", {0}};
    }
    fixed_rec.push(fixed_rec.frame());
    fixed_rec.finish(Evaluation::unknown());
    const auto &fg = *fixed.grids[0].fixed;
    CHECK(grid_text(fg, fixed.grids[0], 0, 0) == "answer=42");
    CHECK(number(cell_value(fg, fixed.grids[0], 0, 0)) == 42);
    CHECK(fixed.grids[0].low == -10 && fixed.grids[0].high == 42);
    CHECK(cell_style(fg, fixed.grids[0], 0, 0).background == 4);
    CHECK(fg.bytes() > 2 * sizeof(Tuple) + 3 * sizeof(int));
    using Pair = std::pair<std::uint64_t, double>;
    AppConfig pair_config;
    pair_config.grid_defaults.set_cell_formatter<Pair>([](const Pair &p) { return std::to_string(p.first); });
    pair_config.grid_defaults.set_cell_color_value<Pair>([](const Pair &p) { return p.first; });
    pair_config.grid_defaults.palette[9007199254740993LL] = {1, 2};
    CaseData pair_data;
    Recorder pr(pair_config, pair_data, budget);
    auto pf = pr.frame();
    const std::array<Pair, 1> pairs{{{9007199254740993ULL, 0.0}}};
    pf.grid(GridView::row(pairs));
    pr.push(std::move(pf));
    error_contains("shape/type changed", [&] {
        auto f = pr.frame();
        const std::array<Pair, 2> larger{{pairs[0], pairs[0]}};
        f.grid(GridView::row(larger));
    });
    pr.finish(Evaluation::unknown());
    CHECK(grid_text(*pair_data.frames[0].grids[0], pair_data.grids[0], 0, 0) == "9007199254740993");
    CHECK(cell_style(*pair_data.frames[0].grids[0], pair_data.grids[0], 0, 0).background == 2);
    CHECK(dynamic_bytes(std::array<Tuple, 1>{{Tuple{"abc", {1, 2}}}}) >= 2 * sizeof(int));
    CHECK(dynamic_bytes(std::optional<std::vector<int>>{{1, 2, 3}}) >= 3 * sizeof(int));
    CHECK(dynamic_bytes(std::pair<std::string, std::vector<int>>{"a", {1}}) >= sizeof(int));
    CHECK(dynamic_bytes(std::pair<const std::string, int>{std::string(100, 'x'), 0}) >= 101);
    CHECK(dynamic_bytes(std::vector<std::vector<int>>{{1}, {2, 3}}) >= 3 * sizeof(int));
    CHECK(dynamic_bytes(std::vector<bool>(10)) >= 2);

    CaseData bad;
    Recorder br(config, bad, budget);
    error_contains("set_cell_formatter", [&] {
        auto f = br.frame();
        f.grid(board);
    });
    GridOptions missing;
    missing.set_cell_color_value<Cell>([](const Cell &c) { return c.owner; });
    error_contains("set_cell_formatter", [&] { br.add_grid("missing", missing); });
    error_contains("types differ",
                   [&] { missing.set_cell_formatter<Other>([](const Other &) { return "x"; }); });
    error_contains("empty cell callback", [&] {
        GridOptions empty;
        empty.set_cell_formatter<Cell>(std::function<std::string(const Cell &)>{});
    });
    const auto bad_id = br.add_grid("typed", options);
    error_contains("element type", [&] {
        auto f = br.frame();
        f.grid(bad_id, std::vector<std::vector<Other>>{{{1}}});
    });
    error_contains("element type", [&] {
        auto f = br.frame();
        f.grid(bad_id, std::vector<std::vector<int>>{{1}});
    });
    error_contains("ragged", [&] {
        auto f = br.frame();
        f.grid(bad_id, std::vector<std::vector<Cell>>{{board[0][0]}, {}});
    });
    error_contains("zero", [&] {
        auto f = br.frame();
        f.grid(bad_id, std::vector<std::vector<Cell>>{});
    });
    // Failed snapshots release their temporary storage and leave the budget usable.
    Budget small_budget{0, 4096};
    CaseData large;
    Recorder lr(config, large, small_budget);
    const auto large_id = lr.add_grid("large", tuple_options);
    const auto before = small_budget.used;
    error_contains("memory budget", [&] {
        auto f = lr.frame();
        f.grid(large_id, std::vector<std::vector<Tuple>>{{Tuple{std::string(10000, 'x'), {1}}}});
    });
    CHECK(small_budget.used == before && large.frames.empty());
    GridOptions overflow_options;
    overflow_options.set_cell_formatter<Cell>([](const Cell &) { return "cell"; });
    overflow_options.set_cell_extra_bytes<Cell>(
        [](const Cell &) { return std::numeric_limits<std::size_t>::max(); });
    const auto overflow_id = lr.add_grid("overflow", overflow_options);
    error_contains("size overflow", [&] {
        auto f = lr.frame();
        f.grid(overflow_id, board);
    });
    CaseData ranges;
    Recorder rr(config, ranges, budget);
    GridOptions colored;
    colored.set_cell_formatter<Cell>([](const Cell &cell) { return std::to_string(cell.owner); });
    colored.set_cell_color_value<Cell>([](const Cell &cell) { return cell.cost; });
    colored.heatmap = true;
    const auto color_id = rr.add_grid("cost", colored);
    board[0][0].cost = std::numeric_limits<double>::quiet_NaN();
    board[0][1].cost = -3;
    auto cf = rr.frame();
    cf.grid(color_id, board);
    rr.push(std::move(cf));
    CHECK(ranges.grids[0].low == -3 && ranges.grids[0].high == -3);
    CHECK(cell_style(*ranges.frames[0].grids[0], ranges.grids[0], 0, 0) == Style{});
    CHECK(cell_style(*ranges.frames[0].grids[0], ranges.grids[0], 0, 1).background == 10);
    std::cout << "composite checks: " << checks << " passed\n";
}
