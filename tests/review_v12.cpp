#include "../ahc_visualizer.hpp"
using namespace ahcvis;
using namespace ahcvis::detail;
static int checks = 0;
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        ++checks;                                                                                            \
        if (!(x))                                                                                            \
            throw std::runtime_error("check failed: " #x);                                                   \
    } while (false)

static CaseData sample(AppConfig &config, int count, std::vector<std::string> grids = {},
                       std::string name = "case", std::size_t height = 4, std::size_t width = 5) {
    CaseData c;
    c.name = std::move(name);
    Budget budget{0, 1 << 24};
    Recorder rec(config, c, budget);
    for (const auto &label : grids) {
        const auto id = rec.add_grid(label);
        rec.set_static_grid(id, std::vector<std::vector<int>>(height, std::vector<int>(width, 1)));
    }
    for (std::size_t i = 0; i < config.static_metrics.size(); ++i)
        rec.set_static(StaticMetricId{i}, 10);
    for (int i = 0; i < count; ++i) {
        auto frame = rec.frame();
        frame.score(5);
        for (std::size_t k = 0; k < config.metrics.size(); ++k)
            frame.set(MetricId{k}, k == 0 ? i % 2 : 7);
        rec.push(std::move(frame));
    }
    rec.finish(Evaluation::valid(5));
    c.complete = true;
    return c;
}
static int bg(const Screen &s, int x, int y) {
    return s.pixels.at(static_cast<std::size_t>(y * s.width + x)).style.background;
}
static std::string row(const Screen &s, int y) {
    std::istringstream input(s.plain());
    std::string text;
    for (int i = 0; i <= y; ++i)
        std::getline(input, text);
    return text;
}
static void keys(Workbench &w, std::string_view text, int width = 160) {
    for (char c : text)
        w.key(c, 30, width);
}
static void grids(const Workbench &w, std::size_t a, std::size_t b) {
    CHECK(w.view(0).grid == a);
    CHECK(w.view(1).grid == b);
}
static void history_tests() {
    AppConfig cfg;
    cfg.metric("variable", {}, false);
    cfg.metric("constant");
    cfg.metric("sparse");
    cfg.static_metric("N", {}, false);
    std::vector<CaseData> cases{sample(cfg, 4)};
    for (auto &f : cases[0].frames)
        f.scalars[2] = {};
    cases[0].frames[1].scalars[2] = 9.0;
    cases[0].frames[2].scalars[2] = std::numeric_limits<double>::quiet_NaN();
    Application ui(cfg, cases);
    ui.key('t');
    auto s = ui.render(180, 16);
    CHECK(row(s, 3).find("Turn") == std::string::npos && row(s, 3).find("Info") == std::string::npos);
    CHECK(s.plain().find("min=max") == std::string::npos);
    for (int r = 4; r < 8; ++r) {
        const auto base = r == 7 ? 14 : -1;
        for (int x : {8, 52, 74, 96})
            CHECK(bg(s, x, r) == base);
        CHECK(bg(s, 30, r) == (r % 2 == 0 ? 12 : 11));
    }
    // Equal values of different numeric types, including signed zero and infinity.
    for (const Value constant : {Value{0.0}, Value{-0.0}, Value{std::uint64_t{0}}, Value{false}}) {
        cases[0].frames[0].scalars[1] = constant;
        for (std::size_t i = 1; i < cases[0].frames.size(); ++i)
            cases[0].frames[i].scalars[1] = 0.0;
        Application equal(cfg, cases);
        equal.key('t');
        CHECK(bg(equal.render(180, 16), 52, 4) == -1);
    }
    for (auto &f : cases[0].frames)
        f.scalars[1] = std::numeric_limits<double>::infinity();
    Application inf(cfg, cases);
    inf.key('t');
    CHECK(bg(inf.render(180, 16), 52, 4) == -1);
    cases[0].frames[2].info.turn = 0; // Zero is valid; scan all saved rows, not just the current row.
    cases[0].frames[1].info = {std::int64_t{INT64_MIN}, "phase", "event", false};
    cases[0].frames[1].action = "move";
    Application meta(cfg, cases);
    meta.key('t');
    s = meta.render(180, 16);
    CHECK(row(s, 3).find("Turn") == 8 && row(s, 3).find("Info") == 30);
    CHECK(row(s, 5).find("-9223372036854775808") != std::string::npos);
    CHECK(row(s, 5).find("phase / event / move") != std::string::npos);
    CHECK(row(s, 6).substr(8, 1) == "0" && row(s, 4).substr(8, 1) == "-");
    for (int r = 4; r < 8; ++r)
        for (int x : {8, 30})
            CHECK(bg(s, x, r) == (r == 7 ? 14 : -1));
    meta.key(Home);
    meta.key(Down);
    meta.key('m');
    CHECK(meta.render(180, 30).plain().find("Event: event") != std::string::npos);
    CHECK(meta.render(180, 30).plain().find("move") != std::string::npos);
    for (auto &f : cases[0].frames) {
        f.info = {};
        f.action.clear();
    }
    for (int kind = 0; kind < 3; ++kind) {
        auto &f = cases[0].frames[0];
        f.info = {};
        f.action.clear();
        (kind == 0 ? f.info.phase : kind == 1 ? f.info.event : f.action) = "日本語";
        Application only_info(cfg, cases);
        only_info.key('t');
        const auto text = only_info.render(180, 16).plain();
        CHECK(text.find("Info") != std::string::npos && text.find("日本語") != std::string::npos);
        CHECK(row(only_info.render(180, 16), 3).find("Turn") == std::string::npos);
    }
    cases[0] = sample(cfg, 1);
    cases[0].frames[0].info.final = true;
    Application single(cfg, cases);
    single.key('t');
    CHECK(row(single.render(180, 16), 3).find("Info") == std::string::npos);
    for (int x : {8, 30, 52, 74, 96})
        CHECK(bg(single.render(180, 16), x, 4) == 14);
    cases[0].frames.clear();
    Application empty(cfg, cases);
    empty.key('t');
    CHECK(empty.render(180, 16).plain().find("No frames recorded") != std::string::npos);
}
static void origin(const Workbench &w, std::size_t r, std::size_t c) {
    for (int side : {0, 1}) {
        CHECK(w.view(side).row == r);
        CHECK(w.view(side).col == c);
    }
}
static void grid_tests() {
    AppConfig cfg;
    std::vector<CaseData> a{sample(cfg, 3, {"terrain", "visits", "extra"})},
        b{sample(cfg, 2, {"visits", "terrain"})}, none;
    finalize_layout(a, {});
    finalize_layout(b, {});
    Workbench w(cfg, a, b);
    grids(w, 0, 1); // Match names even when registration order differs.
    keys(w, "]");
    grids(w, 1, 0);
    keys(w, "sd");
    origin(w, 1, 1);
    keys(w, "bYsd");
    origin(w, 2, 2);
    keys(w, "cwa", 55);
    origin(w, 1, 1);
    keys(w, "x");
    CHECK(w.view(0).changed && w.view(1).changed);
    keys(w, "bcx");
    CHECK(!w.view(0).changed && !w.view(1).changed);
    keys(w, "sssssddddd");
    origin(w, 3, 4);
    keys(w, "wwwwaaaaa");
    origin(w, 0, 0);
    keys(w, "sd");
    keys(w, "[");
    grids(w, 0, 1);
    origin(w, 0, 0);
    keys(w, "b[");
    grids(w, 1, 0);
    keys(w, "]");
    grids(w, 0, 1);
    keys(w, "bc]]");
    grids(w, 2, 0); // Missing target does not silently substitute a grid.
    CHECK(w.render(60, 20).plain().find("Other pane has no grid named extra") != std::string::npos);
    keys(w, "sd");
    CHECK(w.view(0).row == 1 && w.view(0).col == 1);
    CHECK(w.view(1).row == 0 && w.view(1).col == 0);
    keys(w, "[");
    grids(w, 1, 0);
    origin(w, 0, 0);
    keys(w, "g]sdx");
    origin(w, 0, 0);
    CHECK(!w.view(0).changed && !w.view(1).changed);
    grids(w, 1, 0);
    w.key(Escape, 30, 160);
    keys(w, "t]");
    grids(w, 1, 0);
    w.key(Escape, 30, 160);
    keys(w, "csdd");
    auto saved = w.save();
    a[0] = sample(cfg, 3, {"extra", "visits", "terrain"});
    b[0] = sample(cfg, 2, {"terrain", "visits"});
    w.restore(saved, "case");
    grids(w, 1, 1);
    origin(w, 1, 2);
    a.push_back(sample(cfg, 2, {"first", "second"}, "next"));
    b.push_back(sample(cfg, 2, {"second", "first"}, "next"));
    w.restore(saved, "case");
    keys(w, "n");
    grids(w, 0, 1);
    keys(w, "]");
    grids(w, 1, 0);
    keys(w, "p");
    origin(w, 1, 2);
    Workbench same(cfg, a, none);
    keys(same, "c]");
    grids(same, 1, 0);
    keys(same, "sd");
    CHECK(same.view(0).row == 1 && same.view(1).row == 0);
    keys(same, "Y");
    grids(same, 1, 1);
    origin(same, 1, 1);
    keys(same, "bsd");
    origin(same, 2, 2);
    keys(same, "b\tvSD\t");
    origin(same, 3, 3);
    keys(same, "Yw");
    CHECK(same.view(0).row == 2 && same.view(1).row == 3);
    keys(same, "]");
    grids(same, 2, 1);
}
static void unequal_grid_tests() {
    AppConfig cfg;
    std::vector<CaseData> a{sample(cfg, 2, {"map"}, "case", 6, 2)}, b{sample(cfg, 2, {"map"}, "case", 2, 6)};
    Workbench w(cfg, a, b);
    keys(w, "sssddd");
    CHECK(w.view(0).row == 3 && w.view(0).col == 1);
    CHECK(w.view(1).row == 1 && w.view(1).col == 3);
    keys(w, "[]");
    CHECK(w.view(0).row == 3 && w.view(1).col == 3);
    keys(w, "bs");
    CHECK(w.view(0).row == 4 && w.view(1).col == 3);
    const auto saved = w.save();
    w.restore(saved, "case");
    CHECK(w.view(0).row == 4 && w.view(1).col == 3);
    keys(w, "wwwbaad");
    CHECK(w.view(0).row == 1 && w.view(1).col == 2);
    keys(w, "a");
    origin(w, 1, 1);
    keys(w, "aw");
    origin(w, 0, 0);
}
static void scalar_page_tests() {
    AppConfig cfg;
    for (int i = 0; i < 7; ++i)
        cfg.static_metric("fixed" + std::to_string(i));
    for (int i = 0; i < 26; ++i)
        cfg.metric("metric" + std::to_string(i));
    for (bool with_grid : {false, true}) {
        std::vector<std::string> grids;
        if (with_grid)
            grids.push_back("map");
        std::vector<CaseData> a{sample(cfg, 2, grids)}, b{sample(cfg, 2, grids)};
        a[0].frames.back().info.event = "A only";
        Workbench w(cfg, a, b);
        // Widths 43 and 44 straddle the threshold for a second scalar column.
        keys(w, "Jj", 88);
        const auto s = w.render(88, 19);
        for (int side : {0, 1})
            CHECK(w.view(side).static_page == 1 && w.view(side).scalar_page == 1);
        for (int y = 4; y < 17; ++y) {
            const auto line = row(s, y);
            if (line.find("fixed") != std::string::npos || line.find("metric") != std::string::npos ||
                line.find("Frame scalars") != std::string::npos || line.find("Grid map") != std::string::npos)
                CHECK(line.substr(0, 43) == line.substr(44, 43));
        }
        CHECK(s.plain().find("Frame scalars 2/") != std::string::npos);
        keys(w, "bkK", 88);
        for (int side : {0, 1})
            CHECK(w.view(side).static_page == 0 && w.view(side).scalar_page == 0);
        keys(w, "tjj");
        CHECK(w.view(0).scalar_page == 0 && w.view(1).scalar_page == 0);
        w.key(Escape, 19, 88);
        keys(w, "Jjjjjjjj", 88);
        w.render(88, 19);
        CHECK(w.view(0).scalar_page == w.view(1).scalar_page);
        keys(w, "c");
        w.render(180, 60);
        keys(w, "bc");
        w.render(88, 19);
        for (int side : {0, 1})
            CHECK(w.view(side).static_page == 0 && w.view(side).scalar_page == 0);
    }
}
static void paired_history_tests() {
    AppConfig cfg;
    cfg.metric("value", {}, false);
    cfg.static_metric("N", {}, false);
    std::vector<CaseData> a{sample(cfg, 8)}, b{sample(cfg, 3)};
    for (auto *c : {&a[0], &b[0]})
        for (std::size_t i = 0; i < c->frames.size(); ++i)
            c->frames[i].info.turn = static_cast<std::int64_t>(i);
    a[0].frames[5].info.phase = "phase";
    a[0].frames[0].score = 6.0;
    b[0].frames[0].score = 4.0;
    for (auto &f : b[0].frames)
        f.scalars[0] = 1.0;
    b[0].static_scalars[0] = 33.0;
    Workbench w(cfg, a, b);
    keys(w, "bct"); // Open from the shorter side while the board is in single-pane mode.
    auto screen = w.render(160, 30);
    const auto header = row(screen, 2);
    CHECK(header.starts_with("Frame") && header.find("Frame", 1) == std::string::npos);
    CHECK(header.substr(8, 75) == header.substr(84, 75));
    CHECK(header.find("Turn") == std::string::npos && header.find("Info") != std::string::npos);
    CHECK(row(screen, 1).find("[B] 0..2") != std::string::npos);
    CHECK(row(screen, 10).starts_with(">7"));
    CHECK(row(screen, 8).find("phase") != std::string::npos);
    CHECK(row(screen, 8).substr(84).find_first_not_of(" -") == std::string::npos);
    CHECK(row(screen, 3).substr(8, 75).find("10") != std::string::npos);
    CHECK(row(screen, 3).substr(84).find("33") != std::string::npos);
    const auto at = [&](std::string_view label, bool right) {
        const auto pos = header.find(label, right ? 84 : 8);
        CHECK(pos != std::string::npos);
        return static_cast<int>(pos);
    };
    CHECK(bg(screen, at("score", false), 3) == 11 && bg(screen, at("score", true), 3) == 12);
    CHECK(bg(screen, at("1:value", false), 3) == 12 && bg(screen, at("1:value", true), 3) == -1);
    CHECK(bg(screen, at("1:value", true), 10) == 14);
    CHECK(bg(screen, at("p1:N", false), 3) == -1 && bg(screen, at("p1:N", true), 3) == -1);
    keys(w, "m");
    CHECK(w.render(160, 30).plain().find("No frame 7") != std::string::npos);
    keys(w, "b");
    CHECK(w.render(160, 30).plain().find("Frame 7/7") != std::string::npos);
    w.key(Escape, 30, 160);
    keys(w, "=");
    CHECK(row(w.render(160, 30), 5).starts_with(">2"));
    CHECK(w.view(0).frame == 7 && w.view(1).frame == 2);
    keys(w, "b");
    CHECK(row(w.render(160, 30), 5).starts_with(">2"));
    keys(w, "m");
    CHECK(w.render(160, 30).plain().find("Frame 2/2") != std::string::npos);
    keys(w, "bm");
    CHECK(w.render(160, 30).plain().find("focus=A/left") != std::string::npos);
    keys(w, "jjjb");
    CHECK(row(w.render(160, 30), 8).starts_with(">5"));
    keys(w, "\n");
    CHECK(w.view(0).frame == 5 && w.view(1).frame == 2);
    keys(w, "t");
    w.key(Home, 30, 160);
    keys(w, "j");
    w.key(Escape, 30, 160);
    CHECK(w.view(0).frame == 5 && w.view(1).frame == 2);
    keys(w, "t=\n");
    CHECK(w.view(0).frame == 2 && w.view(1).frame == 2);

    // A single missing or different Turn on either side keeps both Turn columns.
    for (auto *c : {&a[0], &b[0]}) {
        auto &turn = c->frames.back().info.turn;
        const auto old = turn;
        for (auto v : {std::optional<std::int64_t>{}, std::optional<std::int64_t>{-7}}) {
            turn = v;
            keys(w, "t");
            screen = w.render(160, 30);
            CHECK(row(screen, 2).substr(8, 4) == "Turn" && row(screen, 2).substr(84, 4) == "Turn");
            const auto y = 2 + static_cast<int>(c->frames.size());
            CHECK(row(screen, y).substr(c == &a[0] ? 8 : 84).starts_with(v ? "-7" : "- "));
            CHECK(bg(screen, 8, 3) == -1 && bg(screen, 84, 3) == -1);
            w.key(Escape, 30, 160);
        }
        turn = old;
    }
    std::vector<CaseData> none;
    Workbench single(cfg, a, none);
    keys(single, "t");
    CHECK(row(single.render(160, 30), 3).find("Turn") != std::string::npos);
}
static void history_layout_tests() {
    AppConfig cfg;
    for (int i = 0; i < 15; ++i)
        cfg.metric("field" + std::to_string(i));
    std::vector<CaseData> a{sample(cfg, 40)}, b{sample(cfg, 32)};
    b[0].frames[0].action = "initial";
    b[0].frames[0].info.turn = 0;
    Workbench w(cfg, a, b);
    keys(w, "t");
    w.key(Home, 12, 41);
    w.key(Right, 12, 41);
    auto s = w.render(41, 12);
    CHECK(row(s, 0).find("columns 2/18") != std::string::npos);
    CHECK(row(s, 2).substr(8, 16) == row(s, 2).substr(25, 16));
    CHECK(row(s, 2).find("Info") != std::string::npos);
    CHECK(row(s, 3).substr(8, 1) == "-" && row(s, 3).substr(25, 7) == "initial");
    w.key(PageDown, 12, 41);
    keys(w, "bo", 41);
    s = w.render(41, 12);
    CHECK(row(s, 2).find("score") != std::string::npos);
    CHECK(s.plain().find(">7 ") != std::string::npos);
    keys(w, "m", 41);
    CHECK(w.render(41, 12).plain().find("Frame 7/31") != std::string::npos);
    keys(w, "?", 41);
    CHECK(w.render(41, 12).plain().find("A/B HISTORY") != std::string::npos);
    keys(w, "b", 41);
    w.key(Escape, 12, 41);
    CHECK(w.render(41, 12).plain().find("Frame 7/31") != std::string::npos);
    w.key(Escape, 12, 41);
    w.key(PageUp, 12, 41);
    keys(w, "o", 41);
    for (int width = 40; width <= 201; ++width) {
        const auto line = row(w.render(width, 16), 2);
        const auto pane = static_cast<std::size_t>((width - 9) / 2);
        CHECK(line[8 + pane] == '|');
        CHECK(line.substr(8, pane) == line.substr(9 + pane, pane));
        CHECK(line.substr(8, pane).find("1:field0") != std::string::npos);
    }
    keys(w, "ooo", 160);
    CHECK(row(w.render(160, 18), 2).find("15:field14") != std::string::npos);
    w.key(Left, 18, 160);
    CHECK(row(w.render(160, 18), 0).find("columns 2/3") != std::string::npos);
    keys(w, "ub", 160);
    CHECK(row(w.render(160, 18), 0).find("columns 1/3") != std::string::npos);
    CHECK(w.render(160, 18).plain().find(">0 ") != std::string::npos);
    w.key(End, 18, 160);
    keys(w, "=\t");
    CHECK(w.view(0).frame == 39 && w.view(1).frame == 31);
}
static void history_empty_tests() {
    AppConfig cfg;
    std::vector<CaseData> a{sample(cfg, 4)}, b{sample(cfg, 2)};
    b[0].frames.clear();
    b[0].failed = true;
    Workbench w(cfg, a, b);
    keys(w, "tb=");
    auto s = w.render(160, 30);
    CHECK(s.plain().find("No frames recorded") != std::string::npos);
    CHECK(row(s, 6).starts_with(">3"));
    CHECK(row(s, 2).find("Turn") == std::string::npos && row(s, 2).find("Info") == std::string::npos);
    keys(w, "m");
    CHECK(w.render(160, 30).plain().find("No frame 3") != std::string::npos);
    keys(w, "b");
    CHECK(w.render(160, 30).plain().find("Frame 3/3") != std::string::npos);
    keys(w, "m\n");
    CHECK(w.view(0).frame == 3 && w.view(1).frame == 0);
    a[0].frames.clear();
    a[0].failed = true;
    Workbench empty(cfg, a, b);
    keys(empty, "t=bmo");
    CHECK(empty.render(41, 12).plain().find("No frames recorded") != std::string::npos);
    keys(empty, "\n");
    CHECK(empty.view(0).frame == 0 && empty.view(1).frame == 0);
}
int main() {
    history_tests();
    grid_tests();
    unequal_grid_tests();
    scalar_page_tests();
    paired_history_tests();
    history_layout_tests();
    history_empty_tests();
    std::cout << "review_v12: " << checks << " checks passed\n";
}
