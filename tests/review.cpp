#include "../ahc_visualizer.hpp"
#include "../templates/lib.hpp"
#include <cassert>
using namespace ahcvis;
using namespace ahcvis::detail;
static int checks = 0;
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        ++checks;                                                                                            \
        if (!(x))                                                                                            \
            throw std::runtime_error("review failed: " #x);                                                  \
    } while (false)
template <class F> void fails(F fn) {
    bool caught = false;
    try {
        fn();
    } catch (const std::exception &) {
        caught = true;
    }
    CHECK(caught);
}
static void recording() {
    AppConfig config;
    CaseData data;
    Budget budget{0, 1024 * 1024};
    Recorder rec(config, data, budget);
    fails([&] { rec.add_grid(""); });
    WallGrid malformed{2, 2, {}, {}, false};
    fails([&] { rec.set_static_walls(malformed); });
    fails([&] {
        auto f = rec.frame();
        f.walls(malformed);
    });
    auto good = WallGrid::from_down_right(std::vector<std::string>{"00"}, std::vector<std::string>{"0", "0"});
    fails([&] { static_cast<void>(good | malformed); });
    auto bad_value = good;
    bad_value.down[0] = 2;
    fails([&] { bad_value.validate(); });
    fails([&] {
        auto f = rec.frame();
        f.grid_as<char>(std::vector<std::vector<int>>{{1000}});
    });
    fails([&] {
        auto f = rec.frame();
        f.grid_as<char32_t>(std::vector<std::vector<int>>{{-1}});
    });
    fails([&] {
        auto f = rec.frame();
        f.grid_as<bool>(std::vector<std::vector<int>>{{2}});
    });
    auto f = rec.frame();
    f.grid_as<bool>(std::vector<std::vector<int>>{{0, 1}});
    const auto before = budget.used;
    f.action(std::string(2000, 'a'));
    const auto longer = budget.used;
    for (int i = 0; i < 10; ++i)
        f.action(std::string(2000, 'b'));
    CHECK(budget.used == longer);
    f.action("short");
    CHECK(budget.used < longer && budget.used >= before);
    rec.push(std::move(f));
    CHECK(data.frames[0].action == "short");
    CHECK(number(data.frames[0].grids[0]->at(0, 1)) == 1);
    {
        Budget small{0, 128};
        CaseData unused;
        Recorder r(config, unused, small);
        std::string text = "x";
        text.reserve(2048);
        fails([&] {
            auto frame = r.frame();
            frame.action(std::move(text));
        });
        CHECK(small.used == 0);
    }
    std::vector<int> flat{1, 2, 3, 4};
    CHECK(GridView::from(flat, 2, 2)[1][0] == 3);
    CHECK(GridView::from(std::span(flat), 2, 2)[1][1] == 4);
    int raw[4] = {5, 6, 7, 8};
    CHECK(GridView::from(std::span(raw), 2, 2)[0][0] == 5);
    CHECK(GridView::from(raw, 2, 2)[1][0] == 7);
    CHECK(GridView::row(raw)[0][3] == 8);
    const std::array<int, 4> fixed{9, 10, 11, 12};
    CHECK(GridView::from(fixed, 2, 2)[1][1] == 12);
    CHECK(GridView::from(std::span(fixed), 2, 2)[1][0] == 11);
    fails([&] { GridView::from(flat, 1, 3); });
    fails([&] { GridView::from(std::vector<int>{}, 0, 1); });
    const auto copied = copy_grid(GridView::from(flat, 2, 2), GridOptions{}, budget);
    flat[0] = 99;
    CHECK(number(copied.at(0, 0)) == 1);
    const auto bits = copy_grid(std::vector<std::vector<bool>>{{true, false}}, GridOptions{}, budget);
    CHECK(number(bits.at(0, 0)) == 1 && number(bits.at(0, 1)) == 0);
    for (const auto &input : {"1 1\n#\n", "1 1\nX\n"}) {
        std::istringstream in(input), out;
        int calls = 0;
        fails([&] { practice::simulate_observed(in, out, [&](const auto &) { ++calls; }); });
        CHECK(calls == 0);
    }
}
static void rendering() {
    Budget budget{0, 1024 * 1024};
    std::string bytes;
    for (int i = 0; i < 256; ++i)
        bytes += static_cast<char>(i);
    const auto chars = copy_grid(std::vector<std::string>{bytes}, GridOptions{}, budget);
    GridDef d;
    for (std::size_t i = 0; i < 256; ++i)
        CHECK(grid_text(chars, d, 0, i) == codepoint(static_cast<char32_t>(i)));
    const double max = std::numeric_limits<double>::max();
    auto g = copy_grid(std::vector<std::vector<double>>{{-max, 0, max}}, GridOptions{}, budget);
    d.options.heatmap = true;
    d.low = -max;
    d.high = max;
    CHECK(cell_style(g, d, 0, 0).background == 4);
    CHECK(cell_style(g, d, 0, 1).background == 10);
    CHECK(cell_style(g, d, 0, 2).background == 1);
    d.low = 1;
    d.high = 2;
    CHECK(cell_style(g, d, 0, 0).background == 4 && cell_style(g, d, 0, 2).background == 1);
    const auto tiny = std::numeric_limits<double>::denorm_min();
    g = copy_grid(std::vector<std::vector<double>>{{-tiny, 0, tiny}}, GridOptions{}, budget);
    d.low = -tiny;
    d.high = tiny;
    CHECK(cell_style(g, d, 0, 1).background == 10);
    CaseData data;
    data.grids.push_back(d);
    auto &def = data.grids[0];
    def.height = 1;
    def.width = 1;
    def.display_width = 3;
    def.options.cell_height = 3;
    def.options.coordinates = false;
    Frame frame;
    frame.grids.push_back(copy_grid(std::vector<std::vector<int>>{{1}}, GridOptions{}, budget));
    Screen screen(20, 10);
    draw_grid(screen, 0, 0, 20, 10, data, frame, 0, ViewState{});
    CHECK(screen.pixels[0].style.background == screen.pixels[40].style.background);
    CHECK(screen.pixels[40].style.background != -1);
    fails([] { Screen bad(-1, 30); });
    fails([] { Screen bad(30, 0); });
    CHECK(shifted(100, 1, 10, true) == 10);
    CHECK(shifted(100, 1, 10, false) == 9);
}
static void ui() {
    AppConfig config;
    for (int i = 0; i < 20; ++i)
        config.static_metric("param" + std::to_string(i));
    for (int i = 0; i < 40; ++i)
        config.metric("metric" + std::to_string(i));
    Budget budget{0, 16 * 1024 * 1024};
    std::vector<CaseData> cases(3);
    for (std::size_t i = 0; i < 3; ++i) {
        cases[i].name = i == 1 ? "skip" : "keep" + std::to_string(i);
        Recorder rec(config, cases[i], budget);
        for (int t = 0; t < 2; ++t) {
            auto f = rec.frame();
            f.grid(std::vector<std::string>(4, "abcd"));
            for (std::size_t k = 0; k < 40; ++k)
                f.set(MetricId{k}, t);
            rec.push(std::move(f));
        }
        rec.finish(Evaluation::valid(i == 0 ? 3 : i == 1 ? 1 : 2));
    }
    finalize_layout(cases, Options{});
    Application app(config, cases);
    const auto press = [&](int key, int w = 60, int h = 16) {
        app.key(key, h, w);
        return app.render(w, h).plain();
    };
    const auto prompt = [&](char key, const std::string &text) {
        app.key(key);
        for (char c : text)
            app.key(c);
        app.key('\n');
    };
    app.render(60, 16);
    for (int i = 0; i < 100; ++i)
        press('j');
    const auto last = app.view().scalar_page;
    CHECK(last > 0);
    press('k');
    CHECK(app.view().scalar_page == last - 1);
    for (int i = 0; i < 100; ++i)
        press('J');
    const auto last_static = app.view().static_page;
    CHECK(last_static > 0);
    press('K');
    CHECK(app.view().static_page == last_static - 1);
    press('m');
    press(PageDown);
    const auto metrics = app.render(60, 16).plain();
    press('?');
    press(Escape);
    CHECK(app.render(60, 16).plain() == metrics);
    CHECK(press(Escape).find("Frame 1/1") != std::string::npos);
    prompt('i', "0 0");
    const auto cell = app.render(60, 16).plain();
    press('?');
    press('?');
    CHECK(app.render(60, 16).plain() == cell);
    CHECK(press(Escape).find("Frame 1/1") != std::string::npos);
    press('m');
    press(End);
    const auto end = app.render(60, 16).plain();
    for (int i = 0; i < 100; ++i)
        press(PageDown);
    CHECK(app.render(60, 16).plain() == end);
    CHECK(press(Up) != end);
    CHECK(press(Home).find("p1: param0") != std::string::npos);
    press(Escape);
    press(Home);
    press('\t');
    press('m');
    press('?');
    press(Escape);
    press(End);
    CHECK(app.render(60, 16).plain().find("40: metric39 = 1") != std::string::npos);
    CHECK(press(Escape).find("Cases 3") != std::string::npos);
    for (int i = 0; i < 100; ++i)
        press('o', 72, 30);
    const auto columns = app.render(72, 30).plain();
    CHECK(press('u', 72, 30) != columns);
    press('v');
    for (int i = 0; i < 100; ++i) {
        press('S');
        press('D');
    }
    CHECK(app.view().row == 3 && app.view().col == 3);
    press('W');
    press('A');
    CHECK(app.view().row == 2 && app.view().col == 2);
    prompt('s', "score desc");
    press(Home);
    press('\t');
    CHECK(app.selected() == 0);
    press('n');
    CHECK(app.selected() == 2);
    press('p');
    CHECK(app.selected() == 0);
    press('\t');
    prompt('s', "missing");
    prompt('/', "");
    press(Home);
    CHECK(app.selected() == 0); // Invalid sort input preserves the previous descending score order.
    press('\t');
    press('\t');
    prompt('/', "keep");
    press(Home);
    press('\t');
    CHECK(app.selected() == 0);
    press('n');
    CHECK(app.selected() == 2);
    std::vector<CaseData> none;
    fails([&] { Application empty(config, none); });
}
static void score_formatting() {
    AppConfig config;
    config.score_options.format = MetricFormat::fixed(2);
    std::vector<CaseData> cases(1);
    Budget budget{0, 1024 * 1024};
    Recorder rec(config, cases[0], budget);
    auto f = rec.frame();
    f.score(1.25);
    rec.push(std::move(f));
    rec.finish(Evaluation::valid(2.5));
    Application app(config, cases);
    auto text = app.render(100, 30).plain();
    CHECK(text.find("provisional=1.25 ") != std::string::npos);
    CHECK(text.find("Final score: 2.50 ") != std::string::npos);
    app.key('\t');
    app.key('v');
    CHECK(app.render(100, 30).plain().find("score=2.50 ") != std::string::npos);
    std::ostringstream output;
    auto *previous = std::cout.rdbuf(output.rdbuf());
    dump(config, cases);
    std::cout.rdbuf(previous);
    CHECK(output.str().find("\t2.50\t1\t") != std::string::npos);
}
int main(int argc, char **argv) {
    if (argc > 1) {
        return run(argc, argv, AppConfig{}, [](std::istream &, std::istream &, Recorder &rec) {
            std::cout << "READY\n" << std::flush;
            for (;;)
                rec.check_cancel();
        });
    }
    recording();
    rendering();
    ui();
    score_formatting();
    AppConfig c;
    const auto opts = parse_options({"--dump", "--", "--input", "--output"}, c);
    CHECK(opts.input == "--input" && opts.output == "--output" && opts.dump);
    fails([&] { parse_options({"in", "out", "--case", ""}, c); });
    c.score_options.format.digits = -1;
    fails([&] { parse_options({"in", "out"}, c); });
    std::cout << "review: " << checks << " checks passed\n";
}
