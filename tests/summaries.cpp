#include "../ahc_visualizer.hpp"
using namespace ahcvis;
using namespace ahcvis::detail;
static int checks = 0;
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        ++checks;                                                                                            \
        if (!(x))                                                                                            \
            throw std::runtime_error("line " + std::to_string(__LINE__) + ": " #x);                          \
    } while (false)
template <class F> void fails(std::string_view text, F f) {
    try {
        f();
    } catch (const std::exception &e) {
        CHECK(std::string(e.what()).find(text) != std::string::npos);
        return;
    }
    throw std::runtime_error("missing failure: " + std::string(text));
}
template <class Board> CaseData snapshot(const Board &board, GridOptions options) {
    AppConfig config;
    CaseData data;
    data.name = "summary.txt";
    Budget budget{0, 1 << 24};
    Recorder rec(config, data, budget);
    const auto id = rec.add_grid("summary", std::move(options));
    auto f = rec.frame();
    f.grid(id, board);
    rec.push(std::move(f));
    rec.finish(Evaluation::valid(0));
    data.complete = true;
    return data;
}
static const Grid &grid(const CaseData &data) { return *data.frames.back().grids.at(0); }
static std::string row(const Screen &screen, int y, int x, int width) {
    std::string text;
    for (int col = x; col < x + width; ++col) {
        const auto &p = screen.pixels.at(static_cast<std::size_t>(y * screen.width + col));
        if (p.columns)
            append_utf8(text, p.ch);
    }
    return text;
}
static SummaryValue aggregate(Summary::Kind kind, std::initializer_list<Value> values) {
    SummaryAccumulator a(kind);
    for (const auto &v : values)
        a.add(v);
    return a.result();
}
static void number_is(const SummaryValue &actual, Value expected) {
    CHECK(!actual.overflow && compare(actual.value, expected) == 0 && !missing(actual.value));
}
struct Cell {
    int visits;
    double cost;
    bool wall;
};
int main() {
    CHECK(format(value_of(1.0), {}, 4) == "1");
    CHECK(format(value_of(1.25), {}, 4) == "1.25");
    CHECK(format(value_of(1.0), MetricFormat::fixed(3)) == "1.000");
    CHECK(format(value_of(1234), {}, 3) == "1e3");
    CHECK(format(value_of(0.001), {}, 4) == "1e-3");
    CHECK(format(value_of(-1e300), {}, 2) == "~");
    GridOptions opts;
    opts.row_summaries = {Summary::sum(),   Summary::mean(),
                          Summary::min(),   Summary::max(),
                          Summary::count(), Summary::count_if<int>("positive", [](int n) { return n>0; })};
    opts.col_summaries = {Summary::sum("列合計"), Summary::mean("平均", MetricFormat::fixed(2))};
    auto data = snapshot(std::vector<std::vector<int>>{{0, 2, 4}, {-3, 0, 9}, {3, 4, 5}}, opts);
    const auto &g = grid(data);
    CHECK(g.row_summaries.size() == 18 && g.col_summaries.size() == 6);
    for (std::size_t i = 0; i < 3; ++i) {
        number_is(g.row_summaries[i], value_of(std::array{6, 6, 12}[i]));
        number_is(g.row_summaries[3 + i], value_of(std::array{2, 2, 4}[i]));
        number_is(g.row_summaries[6 + i], value_of(std::array{0, -3, 3}[i]));
        number_is(g.row_summaries[9 + i], value_of(std::array{4, 9, 5}[i]));
        number_is(g.row_summaries[12 + i], value_of(3));
        number_is(g.row_summaries[15 + i], value_of(std::array{2, 1, 3}[i]));
        number_is(g.col_summaries[i], value_of(std::array{0, 6, 18}[i]));
    }
    CHECK(summary_text(g.col_summaries[5], MetricFormat::fixed(2)) == "6.00");
    CHECK(g.bytes() >= 9 * sizeof(int) + 24 * sizeof(SummaryValue));
    {
        int calls = 0;
        GridOptions composite;
        composite.set_cell_formatter<Cell>([](const Cell &c) { return std::to_string(c.visits); });
        composite.row_summaries = {Summary::sum<Cell>("visits",
                                                      [&](const Cell &c) {
                                                          ++calls;
                                                          return c.visits;
                                                      }),
                                   Summary::mean<Cell>("cost", [](const Cell &c) -> std::optional<double> {
                                       if (c.wall)
                                           return {};
                                       return c.cost;
                                   })};
        composite.col_summaries = {Summary::count_if<Cell>("walls", [](const Cell &c) { return c.wall; }),
                                   Summary::sum<Cell>("position", [](const Cell &, std::size_t r,
                                                                     std::size_t c) { return r * 10 + c; })};
        std::vector<std::vector<Cell>> board{{{2, 1, false}, {4, 99, true}}, {{5, 3, false}, {7, 7, false}}};
        std::vector<CaseData> cases{snapshot(board, composite)};
        CHECK(calls == 4);
        board[0][0].visits = 100;
        number_is(grid(cases[0]).row_summaries[0], value_of(6));
        number_is(grid(cases[0]).row_summaries[2], value_of(1));
        number_is(grid(cases[0]).col_summaries[1], value_of(1));
        number_is(grid(cases[0]).col_summaries[3], value_of(12));
        AppConfig cfg;
        Application app(cfg, cases);
        for (int k = 0; k < 3; ++k)
            app.render(100, 30);
        for (char c : std::string("zi0 0\n"))
            app.key(c);
        auto text = app.render(100, 30).plain();
        CHECK(text.find("visits = 6") != std::string::npos &&
              text.find("Column 0 summaries") != std::string::npos);
        CHECK(calls == 4);
    }
    {
        using Tuple = std::tuple<int, double>;
        GridOptions tuple;
        tuple.set_cell_formatter<Tuple>([](const Tuple &t) { return std::to_string(std::get<0>(t)); });
        tuple.col_summaries = {Summary::sum<Tuple>("cost", [](const Tuple &t) { return std::get<1>(t); })};
        number_is(
            grid(snapshot(std::vector<std::vector<Tuple>>{{{1, 0.5}}, {{2, 1.25}}}, tuple)).col_summaries[0],
            value_of(1.75));
        auto padded = padded_options<int>([](int n) { return std::to_string(n); });
        padded.row_summaries = {
            Summary::sum(), Summary::mean(), Summary::count(),
            Summary::count_if<std::optional<int>>("all", [](const auto &) { return true; })};
        auto p = snapshot(padded_rows(std::vector<std::vector<int>>{{0, 5}, {}}, 2, 3), padded);
        number_is(grid(p).row_summaries[0], value_of(5));
        number_is(grid(p).row_summaries[1], value_of(0));
        number_is(grid(p).row_summaries[2], value_of(2.5));
        CHECK(missing(grid(p).row_summaries[3].value));
        number_is(grid(p).row_summaries[4], value_of(2));
        number_is(grid(p).row_summaries[5], value_of(0));
        number_is(grid(p).row_summaries[6], value_of(2));
        number_is(grid(p).row_summaries[7], value_of(0));
        GridOptions chars;
        chars.row_summaries = {Summary::count(),
                               Summary::count_if<char>("wall", [](char c) { return c == '#'; })};
        auto c = snapshot(std::vector<std::string>{"#.#", "..."}, chars);
        number_is(grid(c).row_summaries[0], value_of(3));
        number_is(grid(c).row_summaries[2], value_of(2));
        chars.row_summaries = {Summary::sum()};
        fails("numeric summary", [&] { snapshot(std::vector<std::string>{".."}, chars); });
    }
    {
        GridOptions normalized;
        normalized.row_summaries = {Summary::sum<long>("long", [](long n) { return n; })};
        number_is(grid(snapshot(std::vector<std::vector<long>>{{1, 2}}, normalized)).row_summaries[0],
                  value_of(3));
        normalized.row_summaries = {Summary::count_if<bool>("bool", [](bool b) { return b; })};
        const bool cells[1][3] = {{true, false, true}};
        number_is(grid(snapshot(cells, normalized)).row_summaries[0], value_of(2));
        normalized.row_summaries = {Summary::sum<double>("mismatch", [](double n) { return n; })};
        fails("extractor type", [&] { snapshot(std::vector<std::vector<int>>{{1}}, normalized); });
        fails("empty cell callback", [] { Summary::sum<int>("empty", std::function<int(const int &)>{}); });
        normalized.row_summaries = {Summary::sum("bad", MetricFormat::fixed(19))};
        fails("summary digits", [&] { snapshot(std::vector<std::vector<int>>{{1}}, normalized); });
        normalized.row_summaries.clear();
        normalized.row_summary_width = 0;
        fails("row_summary_width", [&] { snapshot(std::vector<std::vector<int>>{{1}}, normalized); });
    }
    {
        using K = Summary::Kind;
        const Value hi = UINT64_MAX, lo = INT64_MIN, one = std::int64_t{1};
        number_is(aggregate(K::Sum, {hi}), hi);
        number_is(aggregate(K::Sum, {lo}), lo);
        CHECK(aggregate(K::Sum, {hi, one}).overflow);
        CHECK(aggregate(K::Sum, {lo, std::int64_t{-1}}).overflow);
        number_is(aggregate(K::Sum, {hi, hi, lo, lo}), Value{UINT64_MAX - 1});
        number_is(aggregate(K::Sum, {lo, lo, hi, one}), value_of(0));
        number_is(aggregate(K::Min, {hi, lo, one}), lo);
        number_is(aggregate(K::Max, {hi, lo, one}), hi);
        number_is(aggregate(K::Mean, {hi, hi}), value_of(static_cast<double>(UINT64_MAX)));
        const double max = std::numeric_limits<double>::max(), inf = std::numeric_limits<double>::infinity(),
                     nan = std::numeric_limits<double>::quiet_NaN();
        CHECK(aggregate(K::Sum, {max, max}).overflow);
        number_is(aggregate(K::Mean, {max, max}), value_of(max));
        number_is(aggregate(K::Sum, {max, max, -max}), value_of(max));
        number_is(aggregate(K::Sum, {1e16, 1.0, -1e16}), value_of(1.0));
        number_is(aggregate(K::Count, {nan, Value{}, 0.0}), value_of(1));
        number_is(aggregate(K::Mean, {nan, 2.0, 4.0}), value_of(3));
        number_is(aggregate(K::Sum, {nan, Value{}}), value_of(0));
        CHECK(missing(aggregate(K::Min, {nan}).value) && missing(aggregate(K::Mean, {}).value));
        CHECK(std::isinf(std::get<double>(aggregate(K::Mean, {inf, 1.0}).value)));
        CHECK(std::isnan(std::get<double>(aggregate(K::Sum, {inf, -inf}).value)));
        CHECK(summary_text(aggregate(K::Sum, {hi, one}), {}) == "OVERFLOW");
    }
    {
        AppConfig cfg;
        cfg.save_every = 3;
        CaseData lazy;
        Budget budget{0, 1 << 24};
        Recorder rec(cfg, lazy, budget);
        int calls = 0;
        GridOptions o;
        o.row_summaries = {Summary::sum<int>("calls", [&](int n) {
            ++calls;
            return n;
        })};
        auto moving = rec.add_grid("moving", o), fixed = rec.add_grid("fixed", o);
        rec.set_static_grid(fixed, std::vector<std::vector<int>>{{1, 2}});
        for (int i = 0; i < 6; ++i)
            rec.record({i, "", "", i == 5},
                       [&](auto &f) { f.grid(moving, std::vector<std::vector<int>>{{i, i + 1}}); });
        rec.finish(Evaluation::unknown());
        CHECK(lazy.frames.size() == 3 && calls == 8);
        number_is(lazy.grids[1].fixed->row_summaries[0], value_of(3));
        number_is(lazy.frames[1].grids[0]->row_summaries[0], value_of(7));
        const auto before = budget.used;
        CHECK(before > grid(lazy).bytes());
        AppConfig small;
        CaseData fail;
        Budget limit{0, 100000};
        Recorder limited(small, fail, limit);
        auto id = limited.add_grid("limited", o);
        const auto used = limit.used;
        limit.limit = used + 100;
        fails("memory budget", [&] {
            auto f = limited.frame();
            f.grid(id, std::vector<std::vector<int>>(30, std::vector<int>(1)));
        });
        CHECK(limit.used == used);
        o.row_summaries.clear();
        auto empty = snapshot(std::vector<std::vector<int>>{{1, 2}}, o);
        CHECK(grid(empty).row_summaries.capacity() == 0 && grid(empty).col_summaries.capacity() == 0);
    }
    {
        GridOptions o;
        o.coordinates = false;
        o.cell_width = 4;
        o.row_summaries = {Summary::sum("row sum")};
        o.col_summaries = {Summary::sum("col sum")};
        std::vector<std::vector<int>> board(6, std::vector<int>(8));
        for (int r = 0; r < 6; ++r)
            for (int c = 0; c < 8; ++c)
                board[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)] = r * 10 + c;
        std::vector<CaseData> cases{snapshot(board, o)};
        finalize_layout(cases, Options{});
        ViewState v;
        v.row = 1;
        v.col = 2;
        Screen s(40, 6);
        draw_grid(s, 0, 0, 40, 6, cases[0], cases[0].frames[0], 0, v);
        CHECK(row(s, 1, 29, 10).find("108") != std::string::npos);
        CHECK(row(s, 5, 8, 4).find("162") != std::string::npos);
        CHECK(row(s, 5, 28, 12) == std::string(12, ' '));
        cases[0].grids[0].options.reverse_rows = true;
        Screen reversed(40, 6);
        draw_grid(reversed, 0, 0, 40, 6, cases[0], cases[0].frames[0], 0, v);
        CHECK(row(reversed, 1, 29, 10).find("348") != std::string::npos);
        CHECK(row(reversed, 5, 8, 4).find("162") != std::string::npos);
        Screen offset(60, 20);
        draw_grid(offset, 3, 2, 40, 6, cases[0], cases[0].frames[0], 0, v);
        CHECK(row(offset, 7, 11, 4).find("162") != std::string::npos);
        bool outside_unchanged = true;
        for (int y = 0; y < 20; ++y)
            for (int x = 0; x < 60; ++x)
                if (x < 3 || x >= 43 || y < 2 || y >= 8)
                    outside_unchanged &= offset.pixels[static_cast<std::size_t>(y * 60 + x)].ch == U' ';
        CHECK(outside_unchanged);
        Screen narrow(30, 6);
        draw_grid(narrow, 0, 0, 20, 6, cases[0], cases[0].frames[0], 0, v);
        CHECK(narrow.plain().find("Summaries: enlarge") != std::string::npos);
        Screen hidden(40, 6);
        draw_grid(hidden, 0, 0, 40, 6, cases[0], cases[0].frames[0], 0, v, false);
        CHECK(hidden.plain().find("row sum") == std::string::npos);
        AppConfig cfg;
        Application app(cfg, cases);
        for (char key : std::string("zi1 2\n"))
            app.key(key);
        auto text = app.render(100, 30).plain();
        CHECK(text.find("row sum = 108") != std::string::npos &&
              text.find("col sum = 162") != std::string::npos);
        auto b = cases;
        Workbench w(cfg, cases, b);
        w.key('z', 30, 160);
        CHECK(w.render(160, 30).plain().find("summaries:on") == std::string::npos);
        w.key('b', 30, 160);
        w.key('z', 30, 160);
        text = w.render(160, 30).plain();
        const auto first = text.find("summaries:on");
        CHECK(first != std::string::npos && text.find("summaries:on", first + 1) != std::string::npos);
        CHECK(w.view(0).frame == w.view(1).frame);
        o.col_summaries = {Summary::sum()};
        o.row_summaries.clear();
        o.cell_width = 0;
        std::vector<CaseData> wide{snapshot(std::vector<std::vector<int>>{{600}, {600}}, o)};
        finalize_layout(wide, Options{});
        CHECK(wide[0].grids[0].display_width == 4);
        CHECK(wide[0].grids[0].low == 600 && wide[0].grids[0].high == 600);
        wide[0].grids[0].options.cell_width = 2;
        finalize_layout(wide, Options{});
        CHECK(wide[0].grids[0].display_width == 2);
        Application cards(cfg, cases);
        cards.key('\t');
        cards.key('v');
        CHECK(cards.render(100, 30).plain().find("row sum") == std::string::npos);
        cases[0].grids[0].options.summaries_in_cards = true;
        CHECK(cards.render(100, 30).plain().find("row sum") != std::string::npos);
        cards.key('z');
        CHECK(cards.render(100, 30).plain().find("row sum") == std::string::npos);
    }
    {
        AppConfig cfg;
        CaseData data16; Budget budget{0, 1 << 20}; Recorder rec(cfg, data16, budget);
        GridOptions o;
        o.row_summaries = {Summary::sum<std::int16_t>("small", [](std::int16_t n) { return n; })};
        const auto id = rec.add_grid("compact", o);
        auto f = rec.frame();
        f.grid_as<std::int16_t>(id, std::vector<std::vector<int>>{{100, -40}});
        rec.push(std::move(f)); rec.finish(Evaluation::unknown());
        number_is(grid(data16).row_summaries[0], value_of(60));
        GridOptions w;
        w.coordinates = true; w.lines = true; w.cell_height = 3; w.cell_width = 4;
        w.row_summaries = {Summary::sum("行合計"), Summary::max("最大")};
        w.col_summaries = {Summary::sum("列合計"), Summary::mean("平均")};
        std::vector<CaseData> cases{snapshot(std::vector<std::vector<int>>(6,std::vector<int>(8,1)),w)};
        finalize_layout(cases,Options{});
        ViewState v; v.row = 1; v.col = 1;
        Screen s(90,20); draw_grid(s,3,2,70,14,cases[0],cases[0].frames[0],0,v);
        CHECK(row(s,4,51,10).find("8") != std::string::npos);
        CHECK(row(s,14,11,4).find("6") != std::string::npos);
        CHECK(row(s,15,11,4).find("1") != std::string::npos);
        bool outside = false;
        for(int y=0;y<20;++y)for(int x=0;x<90;++x)
            if(x<3||x>=73||y<2||y>=16) outside |= s.pixels[static_cast<std::size_t>(y*90+x)].ch != U' ';
        CHECK(!outside);
    }
    std::cout << "summaries: " << checks << " checks passed\n";
}
