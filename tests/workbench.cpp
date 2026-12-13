#include "../ahc_visualizer.hpp"
#include <cassert>
using namespace ahcvis;
using namespace ahcvis::detail;
static int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) throw std::runtime_error("check failed: " #x); } while (false)
template <class F> void fails(F f) { bool caught = false; try { f(); } catch (const std::exception &) { caught = true; } CHECK(caught); }
static CaseData history(AppConfig &cfg, int count, bool lazy, std::size_t &bytes) {
    Budget budget{0, 128 * 1024 * 1024}; CaseData data; data.name = "日本語 case.txt";
    Recorder rec(cfg, data, budget);
    for (int t = 0; t < count; ++t) {
        FrameInfo info{t / 2, t % 2 ? "搬出後" : "移動後", t == 7 ? "event" : "", t == count - 1};
        const auto capture = [&](auto &f) { f.set(MetricId{0}, t); f.score(count - t); f.grid(std::vector<std::vector<int>>{{t, 0}, {0, t}}); };
        if (lazy) rec.record(info, capture);
        else { auto f = rec.frame(); f.info(info); capture(f); rec.push(std::move(f)); }
    }
    rec.finish(Evaluation::valid(count)); bytes = budget.used;
    return data;
}
int main() {
    AppConfig config; config.metric("count"); config.save_every = 10;
    std::size_t first = 0, second = 0;
    auto lazy = history(config, 26, true, first), full = history(config, 26, false, second);
    {
        Budget budget{0, 1<<20}; CaseData data; Recorder rec(config, data, budget);
        auto f = rec.frame();
        f.info({0, std::string(1000, 'p'), std::string(500, 'e'), false});
        const auto used = budget.used;
        for (int i = 0; i < 10; ++i) f.info({i, std::string(1000, 'p'), std::string(500, 'e'), false});
        CHECK(budget.used == used);
        f.info({9, "done", "", true});
        CHECK(budget.used < used);
        auto moved = std::move(f); moved.info({9, "done", "", true});
        rec.push(std::move(moved)); rec.finish(Evaluation::valid(0));
        CHECK(data.frames.back().info.phase == "done");
    }
    CHECK(lazy.frames.size() == 5 && full.frames.size() == 5);
    const std::vector<std::size_t> expected{0,7,10,20,25};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        CHECK(lazy.frames[i].source_index == expected[i]);
        CHECK(full.frames[i].source_index == expected[i]);
        CHECK(std::get<std::int64_t>(full.frames[i].scalars[0]) == static_cast<std::int64_t>(expected[i]));
    }
    CHECK(full.observations == 26 && lazy.observations == 26);
    // Legacy push retains the last snapshot even without a final flag.
    {
        Budget budget{0, 1<<20}; CaseData data; Recorder rec(config, data, budget);
        for (int i = 0; i < 10003; ++i) { auto f = rec.frame(); f.set(MetricId{0},i); rec.push(std::move(f)); }
        rec.finish(Evaluation::valid(1));
        CHECK(data.frames.back().source_index == 10002);
        CHECK(data.frames.size() == 1002);
        CHECK(budget.used < 600000);
    }
    {
        Budget budget{0, 1<<20}; CaseData data; Recorder rec(config, data, budget); int calls = 0;
        for (int i = 0; i < 17; ++i) rec.record({}, [&](auto &) { ++calls; });
        CHECK(calls == 2);
        fails([&] { rec.finish(Evaluation::valid(1)); });
    }
    auto rows = padded_rows(std::vector<std::vector<int>>{{0,2},{3}}, 3, 4, Align::End);
    CHECK(!rows[0][0] && rows[0][2] && *rows[0][2] == 0 && *rows[1][3] == 3 && !rows[2][3]);
    auto columns = padded_columns(std::vector<std::vector<int>>{{1,2,3},{4}}, 4, 3);
    CHECK(!columns[0][0] && *columns[1][0] == 3 && *columns[3][0] == 1 && *columns[3][1] == 4);
    fails([] { padded_rows(std::vector<std::vector<int>>{{1,2}}, 1, 1); });
    fails([] { padded_columns(std::vector<std::vector<int>>{{1,2}}, 1, 1); });
    auto bools = padded_rows(std::vector<std::vector<bool>>{{true,false}}, 1, 2);
    CHECK(*bools[0][0] && !*bools[0][1]);
    Coordinates coords{4, 5, 1}; auto point = coords.xy(5, 4);
    CHECK(point.row == 3 && point.col == 4);
    fails([&] { coords.xy(0, 2); });
    fails([&] { coords.row_col(INT64_MIN, 1); });
    {
        AppConfig cfg; CaseData data; Budget budget{0,1<<20}; Recorder rec(cfg,data,budget);
        auto options = padded_options<int>([](int v) { return std::to_string(v); }); options.reverse_rows = true;
        auto id = rec.add_grid("bottom", options);
        auto f = rec.frame(); f.grid(id, rows); f.marker(id, CellPosition{2,3}, "印");
        WallGrid w; w.height=3; w.width=4; w.down.assign(8,0); w.right.assign(9,0); w.down[0]=1;
        f.walls(id,w); rec.push(std::move(f)); rec.finish(Evaluation::valid(1));
        std::vector<CaseData> list; list.push_back(std::move(data)); finalize_layout(list,{});
        Screen screen(65,20); draw_grid(screen,0,0,65,20,list[0],list[0].frames[0],0,{});
        const auto text=screen.plain(); CHECK(text.find("印") != std::string::npos);
        CHECK(screen.pixels[2*65].ch == U'2');
        CHECK(screen.pixels[5*65+3].ch == U'-');
        CHECK(screen.pixels[3*65+3].ch == U' ' );
        CHECK(grid_text(*grid_at(list[0],list[0].frames[0],0), list[0].grids[0],0,0).empty());
        CHECK(grid_text(*grid_at(list[0],list[0].frames[0],0), list[0].grids[0],0,2) == "0");
    }
    std::vector<CaseData> a, b; a.push_back(std::move(lazy)); b.push_back(std::move(full));
    finalize_layout(a,{}); finalize_layout(b,{});
    Application app(config,a);
    CHECK(app.view().frame == 4);
    app.key(Home); app.key('}'); CHECK(app.view().frame == 1);
    app.key('T'); app.key('5'); app.key('\n'); CHECK(app.view().frame == 2);
    app.key('t'); app.key(Home); app.key('\n'); CHECK(app.view().frame == 0);
    app.key('t'); app.key(End); app.key('\n'); CHECK(app.view().frame == 4);
    app.key('e'); CHECK(app.render(100,30).plain().find("event") != std::string::npos); app.key('\n'); CHECK(app.view().frame == 1);
    app.key('{'); CHECK(app.view().frame == 1); // no previous event
    Workbench wb(config,a,b);
    CHECK(wb.render(120,30).plain().find("A/B") != std::string::npos);
    wb.key(Home,30,120); CHECK(wb.view(0).frame == 0 && wb.view(1).frame == 0);
    wb.key('b',30,120); wb.key(Home,30,120); wb.key(Right,30,120);
    CHECK(wb.view(0).frame == 1 && wb.view(1).frame == 1);
    wb.key(End,30,120); CHECK(wb.view(0).frame == 4 && wb.view(1).frame == 4);
    wb.key('\t',30,120); CHECK(wb.render(120,30).plain().find("Winner") != std::string::npos);
    wb.key('f',30,120); CHECK(wb.render(120,30).plain().find("No cases match") != std::string::npos);
    wb.key('f',30,120); wb.key('f',30,120); wb.key('f',30,120); wb.key('\n',30,120);
    auto saved = wb.save(); wb.restore(saved,a[0].name); CHECK(wb.view(1).frame == 4);
    CHECK(wb.render(50,16).plain().find("focus=B/right") != std::string::npos);
    std::vector<CaseData> none; Workbench internal(config,a,none);
    internal.key('c',30,120); internal.key('b',30,120); internal.key(Home,30,120);
    CHECK(internal.view(0).frame == 0 && internal.view(1).frame == 0);
    CHECK(internal.render(120,30).plain().find("Two views") != std::string::npos);
    {
        std::vector<CaseData> many{a[0], a[0], a[0]};
        many[0].name = "a"; many[1].name = "b"; many[2].name = "c";
        Workbench pair(config,many,none);
        pair.key('c',30,120); pair.key('n',30,120); CHECK(pair.selected() == 1);
        pair.key('b',30,120); pair.key('n',30,120); CHECK(pair.selected() == 2);
        pair.key('b',30,120); pair.key('p',30,120); CHECK(pair.selected() == 1);
    }
    {
        AppConfig cfg; for (int i = 0; i < 15; ++i) cfg.metric("metric" + std::to_string(i));
        std::size_t bytes = 0; auto sample = history(cfg,1,false,bytes);
        std::vector<CaseData> many(6,sample);
        for (std::size_t i = 0; i < many.size(); ++i) many[i].name = std::to_string(i);
        finalize_layout(many,{});
        Application reference(cfg,many); Workbench pair(cfg,many,none);
        pair.key('c',40,120);
        for (int key : std::array<int,3>{'\t','v',PageDown}) { reference.key(key,39,120); pair.key(key,40,120); }
        CHECK(pair.selected() == reference.selected());
        reference.key(PageUp,39,120); pair.key(PageUp,40,120);
        CHECK(pair.selected() == reference.selected());
    }
    {
        AppConfig cfg;
        const auto n = cfg.static_metric("N");
        const auto t = cfg.static_metric("T");
        cfg.static_metric("hidden_parameter", {}, false);
        const auto cost = cfg.metric("cost");
        cfg.metric("hidden_value", {}, false);
        auto make = [&](int value) {
            CaseData data; data.name = "test";
            Budget budget{0, 1024 * 1024};
            Recorder rec(cfg, data, budget);
            rec.set_static(n, 20);
            rec.set_static(t, 30);
            auto frame = rec.frame(); frame.set(cost, value);
            rec.push(std::move(frame)); rec.finish(Evaluation::valid(value));
            data.complete = true;
            return data;
        };
        std::vector<CaseData> left{make(5), make(5)}, right{make(9), make(5)};
        for (auto *cases : {&left, &right}) {
            (*cases)[0].name = "case0";
            (*cases)[1].name = "case1";
            (*cases)[1].static_scalars[n.value] = std::int64_t{21};
            (*cases)[1].static_scalars[t.value] = std::int64_t{31};
        }
        right[1].static_scalars[2] = std::int64_t{99}; // Hidden items do not create columns.
        Workbench table(cfg, left, right);
        table.key('\t', 30, 220);
        auto column = [&](int row) {
            std::istringstream lines(table.render(101, 30).plain());
            std::string line;
            for (int i = 0; i <= row; ++i) std::getline(lines, line);
            return line.substr(79, 22);
        };
        auto reload = [&] { table.restore(table.save(), "case0"); };
        auto separate = [&](bool expect_separate) {
            const auto text = table.render(220, 30).plain();
            CHECK((text.find("A:N") != std::string::npos) == expect_separate);
            CHECK((text.find("B:N") != std::string::npos) == expect_separate);
            CHECK(text.find("A:T") == std::string::npos && text.find("B:T") == std::string::npos);
            CHECK(text.find("A:cost") != std::string::npos && text.find("B:cost") != std::string::npos);
            CHECK(text.find("hidden_") == std::string::npos);
        };
        separate(false);
        CHECK(column(2) == fit("N", 22) && column(3) == fit("20", 22));
        CHECK(column(4) == fit("21", 22));

        right[1].static_scalars[n.value] = std::int64_t{42};
        reload(); separate(true);
        CHECK(column(2) == fit("A:N", 22) && column(3) == fit("20", 22));
        table.key('o', 30, 101);
        CHECK(column(2) == fit("B:N", 22) && column(3) == fit("20", 22));
        CHECK(column(4) == fit("42", 22));
        for (int key : std::string("/case0\n")) table.key(key, 30, 220);
        separate(true); // A difference outside the search result still requires both columns.
        for (int i = 0; i < 4; ++i) { table.key('f', 30, 220); separate(true); }
        for (int key : std::string("/\n")) table.key(key, 30, 220);
        right[1].static_scalars[n.value] = std::int64_t{21};
        reload(); separate(false);

        const auto nan = std::numeric_limits<double>::quiet_NaN();
        const auto inf = std::numeric_limits<double>::infinity();
        const auto check_pair = [&](Value a_value, Value b_value, bool expect_separate) {
            left[0].static_scalars[n.value] = a_value;
            right[0].static_scalars[n.value] = b_value;
            reload(); separate(expect_separate);
        };
        check_pair({}, {}, false);
        CHECK(column(3) == fit("-", 22));
        check_pair({}, std::uint64_t{UINT64_MAX}, true);
        CHECK(column(2) == fit("A:N", 22) && column(3) == fit("-", 22));
        table.key('o', 30, 101);
        CHECK(column(2) == fit("B:N", 22));
        CHECK(column(3) == fit("18446744073709551615", 22));
        check_pair(std::int64_t{20}, {}, true);
        table.key('o', 30, 101); CHECK(column(3) == fit("-", 22));
        check_pair(nan, {}, true);
        check_pair({}, nan, true);
        check_pair(nan, nan, false);
        check_pair(nan, 0.0, true);
        check_pair(inf, inf, false);
        check_pair(inf, -inf, true);
        check_pair(std::int64_t{20}, std::uint64_t{20}, false);
        check_pair(std::int64_t{20}, 20.0, false);
        check_pair(true, std::int64_t{1}, false);
        check_pair(std::int64_t{9007199254740993LL}, 9007199254740992.0, true);
        check_pair(std::uint64_t{UINT64_MAX}, std::uint64_t{UINT64_MAX - 1}, true);
        cfg.static_metrics[n.value].format = MetricFormat::fixed(1);
        check_pair(1.01, 1.04, true);
        cfg.static_metrics[n.value].format = MetricFormat{};
        check_pair(std::int64_t{20}, std::int64_t{21}, true);
        for (int i = 0; i < 4; ++i) { table.key('o', 30, 101); table.render(101, 30); }
        CHECK(column(2) == fit("B:cost", 22));
        right[0].static_scalars[n.value] = std::int64_t{20};
        reload(); // A column-page index is clamped when equal values share one column.
        CHECK(column(2) == fit("B:cost", 22));
        table.key('u', 30, 101); CHECK(column(2) == fit("A:cost", 22));
        table.render(220, 30); CHECK(column(2) == fit("N", 22));
        table.render(70, 12); CHECK(column(2) == fit("N", 22));
        table.key('m', 30, 220);
        const auto details = table.render(220, 30).plain();
        CHECK(details.find("cost = 5") != std::string::npos && details.find("cost = 9") != std::string::npos);

        right[0].static_scalars[n.value] = {};
        Workbench initial_difference(cfg, left, right);
        initial_difference.key('\t', 30, 220);
        CHECK(initial_difference.render(220, 30).plain().find("B:N") != std::string::npos);
    }
    auto options = parse_options({"in","out","out_b","--save-every","7"},config);
    CHECK(options.output_b == "out_b" && config.save_every == 7);
    fails([&] { parse_options({"in","out","--save-every","0"},config); });
    std::cout << "workbench: " << checks << " checks passed\n";
}
