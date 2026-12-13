#include "../ahc_visualizer.hpp"
#include <cassert>
#include <climits>
using namespace ahcvis;
using namespace ahcvis::detail;
static int checks = 0;
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        ++checks;                                                                                            \
        if (!(x))                                                                                            \
            throw std::runtime_error("failed: " #x);                                                         \
    } while (false)
template <class F> void fails(F f) {
    bool threw = false;
    try {
        f();
    } catch (const std::exception &) {
        threw = true;
    }
    CHECK(threw);
}
static void static_scalar_checks() {
    AppConfig config;
    const auto n = config.static_metric("N");
    const auto hidden = config.static_metric("private", {}, false);
    const auto t = config.static_metric("T", MetricFormat::fixed(2));
    const auto missing_id = config.static_metric();
    const auto dynamic = config.metric("count");
    const auto hidden_dynamic = config.metric("debug", {}, false);
    CHECK(config.static_metrics[3].label == "p4");
    CHECK(config.metrics[0].show_in_list && !config.metrics[1].show_in_list);
    fails([&] { config.static_metric("bad", MetricFormat::fixed(19)); });
    Budget budget{0, 1024 * 1024};
    std::vector<CaseData> cases(3);
    for (std::size_t i = 0; i < cases.size(); ++i) {
        auto &c = cases[i];
        c.name = std::to_string(i);
        const auto before = budget.used;
        Recorder rec(config, c, budget);
        CHECK(budget.used - before == 4 * sizeof(Value));
        fails([&] { rec.set_static(StaticMetricId{99}, 0); });
        rec.set_static(n, std::uint64_t{9007199254740993ULL} + i);
        rec.set_static(hidden, 9 - i);
        rec.set_static(t, 1.25 + static_cast<double>(i));
        CHECK(c.static_scalars[missing_id.value].index() == 0);
        if (i == 2) {
            c.failed = true;
            c.diagnostic = "output parse failed before frame";
            continue;
        }
        for (int frame = 0; frame < 2; ++frame) {
            auto f = rec.frame();
            f.set(dynamic, static_cast<std::size_t>(frame) + 10 * i);
            f.set(hidden_dynamic, 1 - i);
            f.grid(std::vector<std::string>{"ABC"});
            rec.push(std::move(f));
        }
        CHECK(c.frames[0].scalars.size() == 2 && c.frames[1].scalars.size() == 2);
        fails([&] { rec.set_static(n, 0); });
        rec.finish(Evaluation::valid(100));
        fails([&] { rec.set_static(n, 0); });
    }
    finalize_layout(cases, Options{});
    Application app(config, cases);
    auto screen = app.render(100, 30).plain();
    CHECK(screen.find("Case parameters") < screen.find("Frame 1/1"));
    CHECK(screen.find("Frame 1/1") < screen.find("Frame scalars"));
    CHECK(screen.find("Frame scalars") < screen.find("Grid grid"));
    CHECK(screen.find("private") != std::string::npos && screen.find("debug") != std::string::npos);
    app.key(Home);
    CHECK(app.view().frame == 0);
    CHECK(app.render(100, 30).plain().find("1.25") != std::string::npos);
    CHECK(std::get<std::uint64_t>(cases[0].static_scalars[0]) == 9007199254740993ULL);
    app.key('\t');
    screen = app.render(120, 30).plain();
    CHECK(screen.find("private") == std::string::npos && screen.find("debug") == std::string::npos);
    CHECK(screen.find("N ") < screen.find("T ") && screen.find("T ") < screen.find("count"));
    CHECK(screen.find("3.25") != std::string::npos); // statics survive zero-frame output errors
    app.key('v');
    screen = app.render(100, 30).plain();
    CHECK(screen.find("private") == std::string::npos && screen.find("debug") == std::string::npos);
    CHECK(screen.find("T ") < screen.find("ABC"));
    CHECK(screen.find("3.25") != std::string::npos);
    app.key('m');
    screen = app.render(100, 30).plain();
    CHECK(screen.find("p1: N = 9007199254740993") != std::string::npos);
    CHECK(screen.find("p2: private = 9") != std::string::npos);
    CHECK(screen.find("2: debug = 1") != std::string::npos);
    app.key(ahcvis::detail::Escape);
    const auto sort_by = [&](const std::string &key) {
        app.key('s');
        for (char ch : key)
            app.key(ch);
        app.key('\n');
        app.key(Home);
    };
    sort_by("p1 desc");
    CHECK(app.selected() == 2); // exact uint64 order, including a zero-frame case
    sort_by("p1 asc");
    CHECK(app.selected() == 0);
    sort_by("p2");
    CHECK(app.selected() == 2); // hidden statics can still sort
    sort_by("2");
    CHECK(app.selected() == 1); // dynamic ID still means registration number, missing last
    app.key(End);
    CHECK(app.selected() == 2);
    app.key('\t');
    screen = app.render(100, 30).plain();
    CHECK(screen.find("3.25") != std::string::npos);
    CHECK(screen.find("output parse failed before frame") != std::string::npos);
    // Narrow list: hidden fields never consume visible column pages.
    Application table(config, cases);
    table.key('\t');
    CHECK(table.render(72, 30).plain().find("count") == std::string::npos);
    table.key('o');
    screen = table.render(72, 30).plain();
    CHECK(screen.find("count") != std::string::npos && screen.find("private") == std::string::npos);
    // All fields hidden: table/cards are empty, detail still has every value.
    AppConfig hidden_config = config;
    for (auto &m : hidden_config.metrics)
        m.show_in_list = false;
    for (auto &m : hidden_config.static_metrics)
        m.show_in_list = false;
    Application hidden_app(hidden_config, cases);
    hidden_app.key('\t');
    CHECK(hidden_app.render(100, 30).plain().find("count") == std::string::npos);
    hidden_app.key('v');
    CHECK(hidden_app.render(100, 30).plain().find("1.25") == std::string::npos);
    hidden_app.key('\t');
    CHECK(hidden_app.render(100, 30).plain().find("1.25") != std::string::npos);
    // Many statics wrap/page independently from dynamic fields and the current frame.
    AppConfig many;
    for (int i = 0; i < 19; ++i) {
        many.static_metric("param" + std::to_string(i));
        many.metric("metric" + std::to_string(i));
    }
    std::vector<CaseData> many_cases(1);
    Recorder mr(many, many_cases[0], budget);
    for (int i = 0; i < 2; ++i) {
        auto f = mr.frame();
        mr.push(std::move(f));
    }
    mr.finish(Evaluation::unknown());
    Application paged(many, many_cases);
    const auto first = paged.render(60, 16).plain();
    CHECK(first.find("param0") != std::string::npos && first.find("param4") == std::string::npos);
    paged.key('J');
    screen = paged.render(60, 16).plain();
    CHECK(screen.find("param4") != std::string::npos && screen.find("param0") == std::string::npos);
    CHECK(paged.view().frame == 1 && paged.view().scalar_page == 0);
    paged.key('j');
    CHECK(paged.view().static_page == 1 && paged.view().scalar_page == 1);
    paged.key('K');
    paged.key('k');
    CHECK(paged.render(60, 16).plain() == first);
    // Fixed data is charged once even with no frames, and subject to the same budget.
    Budget too_small{0, sizeof(Value)};
    CaseData unused;
    fails([&] { Recorder rec(config, unused, too_small); });
}

int main() {
    static_scalar_checks();
    CHECK(compare(Value{std::uint64_t{9007199254740993ULL}}, Value{9007199254740992.0}) > 0);
    CHECK(compare(Value{std::uint64_t{UINT64_MAX}}, Value{0x1p64}) < 0);
    CHECK(compare(Value{std::int64_t{INT64_MIN}}, Value{-0x1p63}) == 0);
    CHECK(compare(value_of(-1), value_of(1U)) < 0);
    CHECK(compare(value_of(-2), value_of(-1.5)) < 0);
    CHECK(compare(value_of(0), value_of(-0.5)) > 0);
    CHECK(compare(value_of(std::numeric_limits<double>::infinity()), value_of(UINT64_MAX)) > 0);
    CHECK(format(value_of(UINT64_MAX)) == "18446744073709551615");
    CHECK(ascii("\x1b[31m") == "\\x1B[31m");
    CHECK(positive("10") == 10);
    fails([] { positive("-1"); });
    fails([] { positive("0"); });
    fails([] { positive("184467440737095516160"); });
    CHECK(shifted(3, std::numeric_limits<std::size_t>::max(), 10, true) == 10);
    CHECK(shifted(3, std::numeric_limits<std::size_t>::max(), 10, false) == 0);
    KeyDecoder decoder;
    decoder.feed("\x1b[");
    CHECK(decoder.next() == None);
    decoder.feed("6~");
    CHECK(decoder.next() == PageDown);
    decoder.feed("\x1bOA\x1b[5~q");
    CHECK(decoder.next() == Up);
    CHECK(decoder.next() == PageUp);
    CHECK(decoder.next() == 'q');
    decoder.feed("\x1b");
    CHECK(decoder.next(true) == ahcvis::detail::Escape);
    decoder.feed("\x1b[99~a");
    CHECK(decoder.next() == None);
    CHECK(decoder.next() == 'a');
    auto walls =
        WallGrid::from_down_right(std::vector<std::string>{"01"}, std::vector<std::string>{"0", "1"});
    CHECK(walls.height == 2 && walls.width == 2 && walls.down[0] == 0 && walls.right[1] == 1);
    auto one = WallGrid::from_down_right(std::vector<std::string>{}, std::vector<std::string>{""});
    CHECK(one.height == 1 && one.width == 1);
    fails([] { WallGrid::from_down_right(std::vector<std::string>{"2"}, std::vector<std::string>{"", ""}); });
    AppConfig config;
    std::vector<MetricId> ids;
    for (int i = 0; i < 12; ++i)
        ids.push_back(config.metric("metric" + std::to_string(i)));
    CaseData data;
    data.name = "1.txt";
    Budget budget{0, 16 * 1024 * 1024};
    Recorder rec(config, data, budget);
    auto board = std::vector<std::vector<int>>{{1, 2, 3}, {4, 5, 6}};
    for (int t = 0; t <= 25; ++t) {
        auto frame = rec.frame();
        board[0][0] = t;
        frame.grid_as<std::uint16_t>(board);
        for (std::size_t i = 0; i < ids.size(); ++i)
            frame.set(ids[i], t + static_cast<int>(i));
        frame.marker(0, 1, "P");
        rec.push(std::move(frame));
    }
    board[0][0] = 999;
    CHECK(number(data.frames[0].grids[0]->at(0, 0)) == 0);
    CHECK(number(data.frames.back().grids[0]->at(0, 0)) == 25);
    rec.finish(Evaluation::valid(7));
    fails([&] { rec.frame(); });
    std::vector<CaseData> cases;
    cases.push_back(std::move(data));
    CaseData scalar;
    scalar.name = "2.txt";
    Recorder sr(config, scalar, budget);
    for (int i = 0; i < 3; ++i) {
        auto f = sr.frame();
        f.set(ids[0], i);
        sr.push(std::move(f));
    }
    sr.finish(Evaluation::invalid("goal not reached", value_of(0)));
    cases.push_back(std::move(scalar));
    Options options;
    finalize_layout(cases, options);
    Application app(config, cases);
    CHECK(app.view().frame == 25);
    app.key(PageUp);
    CHECK(app.view().frame == 15);
    app.key(Home);
    CHECK(app.view().frame == 0);
    app.key(End);
    CHECK(app.view().frame == 25);
    app.key(' ');
    CHECK(app.playing() && app.view().frame == 0);
    app.key(Right);
    CHECK(!app.playing() && app.view().frame == 1);
    app.key('n');
    CHECK(app.selected() == 1 && app.view().frame == 2);
    app.key('p');
    CHECK(app.view().frame == 1);
    auto plain = app.render(80, 30).plain();
    CHECK(plain.find("metric0") != std::string::npos && plain.find("metric11") != std::string::npos);
    app.key('\t');
    app.key('v');
    CHECK(app.render(80, 30).plain().find("2.txt") != std::string::npos);
    app.key('\t');
    app.key('g');
    app.key('2');
    app.key('0');
    app.key('\n');
    CHECK(app.view().frame == 20);
    app.key('g');
    app.key('q');
    CHECK(app.key(ahcvis::detail::Escape));
    CHECK(app.view().frame == 20);
    CHECK(app.render(30, 8).plain().find("Enlarge") != std::string::npos);
    AppConfig no_metrics;
    CaseData small;
    Recorder r2(no_metrics, small, budget);
    fails([&] {
        auto f = r2.frame();
        f.grid(std::vector<std::vector<int>>{{1}, {2, 3}});
    });
    fails([&] {
        auto f = r2.frame();
        f.grid_as<std::uint8_t>(std::vector<std::vector<int>>{{-1}});
    });
    fails([&] {
        auto f = r2.frame();
        f.grid_as<std::uint8_t>(std::vector<std::vector<int>>{{256}});
    });
    {
        auto f = r2.frame();
        f.grid(std::vector<std::string>{"AB"});
        r2.push(std::move(f));
    }
    CHECK(grid_text(*small.frames[0].grids[0], small.grids[0], 0, 0) == "A");
    fails([&] {
        auto f = r2.frame();
        r2.push(std::move(f));
    });
    fails([&] { r2.add_grid("late"); });
    fails([&] {
        auto f = r2.frame();
        f.score(std::numeric_limits<double>::infinity());
    });
    Budget tiny{0, 10};
    CaseData too_big;
    Recorder r3(no_metrics, too_big, tiny);
    fails([&] {
        auto f = r3.frame();
        f.grid(board);
    });
    CaseData fixed;
    Recorder r4(no_metrics, fixed, budget);
    r4.set_static_grid(std::vector<std::string>{"..."});
    {
        auto f = r4.frame();
        f.marker(0, 1);
        r4.push(std::move(f));
    }
    CHECK(fixed.frames[0].grids.empty());
    {
        auto f = r4.frame();
        f.marker(9, 9);
        fails([&] { r4.push(std::move(f)); });
    }
    CaseData window;
    window.name = "window";
    Recorder r5(no_metrics, window, budget);
    r5.timeline(TimelineKind::Windowed);
    for (int i = 0; i < 3; ++i) {
        auto f = r5.frame();
        r5.push(std::move(f));
    }
    r5.finish(Evaluation::unknown());
    std::vector<CaseData> windows;
    windows.push_back(std::move(window));
    Application wa(no_metrics, windows);
    CHECK(wa.view().frame == 0);
    std::vector<CaseData> comparison(2);
    for (std::size_t i = 0; i < comparison.size(); ++i) {
        comparison[i].name = std::to_string(i);
        Recorder recording(no_metrics, comparison[i], budget);
        const auto id = recording.add_grid(i == 0 ? "alpha" : "beta");
        auto frame = recording.frame();
        frame.grid(id, std::vector<std::string>(20, "123"));
        recording.push(std::move(frame));
        recording.finish(Evaluation::unknown());
    }
    finalize_layout(comparison, options);
    Application ca(no_metrics, comparison);
    ca.key('\t');
    CHECK(ca.render(40, 30).plain().find("UNKNOWN FINAL") != std::string::npos);
    ca.key('v');
    ca.key(Down);
    CHECK(ca.render(80, 30).plain().find("No grid named alpha") != std::string::npos);
    ca.key(']');
    CHECK(ca.render(80, 30).plain().find("No grid named beta") == std::string::npos);
    std::filesystem::path temporary;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    for (unsigned attempt = 0;; ++attempt) {
        temporary = std::filesystem::temp_directory_path() /
                    ("ahcvis_core_" + std::to_string(stamp) + "_" + std::to_string(attempt));
        if (std::filesystem::create_directory(temporary))
            break;
    }
    std::filesystem::create_directories(temporary / "in");
    std::filesystem::create_directories(temporary / "out");
    for (const auto *name : {"2.txt", "10.txt", "1.txt"}) {
        std::ofstream(temporary / "in" / name) << "x";
        std::ofstream(temporary / "out" / name) << "x";
    }
    std::ofstream(temporary / "in" / "only.txt") << "x";
    const auto unicode_name = std::filesystem::path(u8"空 白.txt");
    std::ofstream(temporary / "in" / unicode_name) << "x";
    std::ofstream(temporary / "out" / unicode_name) << "x";
    std::ofstream(temporary / "in" / "Case.txt") << "x";
    std::ofstream(temporary / "out" / "case.txt") << "x";
    Options dirs;
    dirs.input = temporary / "in";
    dirs.output = temporary / "out";
    auto matched = candidates(dirs);
    CHECK(matched.size() == 4 && matched[0].name == "1.txt" && matched[1].name == "10.txt" &&
          matched[2].name == "2.txt");
    CHECK(std::ifstream(matched[3].input).get() == 'x');
    dirs.only_case = "2.txt";
    CHECK(candidates(dirs).size() == 1);
    dirs.only_case = "none";
    fails([&] { candidates(dirs); });
    std::filesystem::remove_all(temporary);
    AppConfig cli;
    cli.page_step = 17;
    parse_options({"in", "out", "--page-step", "9"}, cli);
    CHECK(cli.page_step == 9);
    std::cout << "core: " << checks << " checks passed\n";
}
