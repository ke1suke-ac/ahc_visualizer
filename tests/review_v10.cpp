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
template <class F> void fails(F f) {
    bool caught = false;
    try {
        f();
    } catch (const std::exception &) {
        caught = true;
    }
    CHECK(caught);
}
static CaseData sample(AppConfig &config, int count, std::string name = "case") {
    CaseData data;
    data.name = std::move(name);
    Budget budget{0, 1 << 24};
    Recorder rec(config, data, budget);
    for (std::size_t i = 0; i < config.static_metrics.size(); ++i)
        rec.set_static(StaticMetricId{i}, 5);
    for (int i = 0; i < count; ++i) {
        auto f = rec.frame();
        f.info({i * 10, "移動後", i % 2 ? "注目" : "", false});
        f.score(i % 4 == 0 ? 3 : i % 4 == 2 ? 4 : 1);
        if (!config.metrics.empty())
            f.set(MetricId{0}, UINT64_MAX - static_cast<std::uint64_t>(i % 2 == 0));
        if (config.metrics.size() > 1 && i % 4 != 3)
            f.set(MetricId{1}, i % 4 == 0   ? std::numeric_limits<double>::quiet_NaN()
                               : i % 4 == 1 ? 3.0
                                            : 0.0);
        rec.push(std::move(f));
    }
    rec.finish(Evaluation::valid(100));
    data.complete = true;
    return data;
}
static void keys(Workbench &w, std::string_view text) {
    for (char c : text)
        w.key(c, 30, 160);
}
static void expect_frames(Workbench &w, std::size_t left, std::size_t right) {
    CHECK(w.view(0).frame == left);
    CHECK(w.view(1).frame == right);
}
static int background(const Screen &s, int x, int y) {
    return s.pixels[static_cast<std::size_t>(y * s.width + x)].style.background;
}
int main() {
    AppConfig cfg;
    cfg.metric("整数", {}, false);
    cfg.metric("欠損", MetricFormat::fixed(1));
    cfg.static_metric("N", {}, false);
    std::vector<CaseData> one{sample(cfg, 4)};
    Application app(cfg, one);
    app.key('t');
    auto screen = app.render(150, 14);
    auto text = screen.plain();
    CHECK(text.find("History: all scalars") != std::string::npos);
    CHECK(text.find("1:整数") != std::string::npos && text.find("2:欠損") != std::string::npos &&
          text.find("p1:N") != std::string::npos);
    CHECK(background(screen, 52, 5) == 12 && background(screen, 52, 7) == 12); // tied minima
    CHECK(background(screen, 52, 6) == 11);                                    // maximum
    CHECK(background(screen, 74, 4) == 12 && background(screen, 74, 6) == 12); // exact uint64 extrema
    CHECK(background(screen, 74, 5) == 11 && background(screen, 74, 7) == 11);
    CHECK(background(screen, 96, 4) == -1 && background(screen, 96, 7) == 14); // NaN/missing not extrema
    CHECK(background(screen, 96, 5) == 11 && background(screen, 96, 6) == 12);
    for (int row = 4; row < 8; ++row)
        CHECK(background(screen, 118, row) == (row == 7 ? 14 : -1)); // static: no extrema
    app.key(Home);
    CHECK(app.view().frame == 3); // selection does not jump until Enter
    app.key('m');
    text = app.render(120, 30).plain();
    CHECK(text.find("Frame 0/3  Raw 0/3  Turn 0  移動後") != std::string::npos);
    CHECK(text.find("18446744073709551614") != std::string::npos && text.find("NaN") != std::string::npos);
    app.key(Escape);
    app.key('?');
    CHECK(app.render(120, 30).plain().find("all scalar history") != std::string::npos);
    app.key(Escape);
    app.key('$');
    app.key('^');
    app.key('\n');
    CHECK(app.view().frame == 0); // deleted keys do not change selection
    app.key('t');
    app.render(40, 12);
    app.key(Right, 12, 40);
    text = app.render(40, 12).plain();
    CHECK(text.find("columns 2/6") != std::string::npos && text.find("Info") != std::string::npos);
    app.key('o', 12, 40);
    app.key('o', 12, 40);
    app.key('o', 12, 40);
    CHECK(app.render(40, 12).plain().find("columns 5/6") != std::string::npos);
    app.key('u', 12, 40);
    CHECK(app.render(40, 12).plain().find("columns 4/6") != std::string::npos);
    app.render(150, 14);
    CHECK(app.render(150, 14).plain().find("columns 1/1") != std::string::npos);
    app.key(End);
    app.key('\n');
    CHECK(app.view().frame == 3);
    text = app.render(140, 30).plain();
    std::istringstream lines(text);
    std::string line;
    int metadata = 0;
    while (std::getline(lines, line))
        if (line.find("Raw ") != std::string::npos) {
            CHECK(line.find("Frame 3/3") != std::string::npos && line.find("Turn 30") != std::string::npos &&
                  line.find("移動後") != std::string::npos);
            ++metadata;
        }
    CHECK(metadata == 1);
    text = app.render(79, 30).plain();
    CHECK(text.find("Frame 3/3  Raw 3/3  Turn 30  移動後  PAUSE 10 fps") != std::string::npos);
    CHECK(text.find("Final score: 100  provisional=1") != std::string::npos);
    {
        AppConfig empty;
        std::vector<CaseData> cases{sample(empty, 1)};
        Application ui(empty, cases);
        ui.key('t');
        CHECK(background(ui.render(40, 12), 8, 4) == 14); // selected row, no extrema on a constant score
        cases[0].frames.clear();
        Application no_frames(empty, cases);
        no_frames.key('t');
        CHECK(no_frames.render(40, 12).plain().find("No frames recorded") != std::string::npos);
        no_frames.key('m');
        no_frames.key('\n');
    }
    {
        AppConfig many;
        for (int i = 0; i < 37; ++i)
            many.metric("metric" + std::to_string(i), {}, false);
        std::vector<CaseData> cases{sample(many, 30)};
        for (auto &frame : cases[0].frames)
            frame.info = {};
        Application ui(many, cases);
        ui.key('t');
        ui.key(Home);
        ui.key(PageDown, 12, 40);
        ui.key('m');
        CHECK(ui.render(100, 100).plain().find("Frame 6/29") != std::string::npos);
        ui.key(Escape);
        for (int i = 0; i < 45; ++i)
            ui.key(Right, 12, 40);
        CHECK(ui.render(40, 12).plain().find("37:metric36") !=
              std::string::npos); // hidden list metric still in history
        CHECK(background(ui.render(40, 12), 8, 4) != 12 && background(ui.render(40, 12), 8, 4) != 11 &&
              background(ui.render(40, 12), 8, 4) != 13);
    }
    {
        AppConfig infinities;
        std::vector<CaseData> cases{sample(infinities, 3)};
        for (auto &frame : cases[0].frames)
            frame.info = {};
        cases[0].frames[0].score = -std::numeric_limits<double>::infinity();
        cases[0].frames[1].score = 0.0;
        cases[0].frames[2].score = std::numeric_limits<double>::infinity();
        Application ui(infinities, cases);
        ui.key('t');
        const auto s = ui.render(40, 12);
        CHECK(background(s, 8, 4) == 12 && background(s, 8, 6) == 11);
        CHECK(background(s, 8, 5) == -1);
    }
    std::vector<CaseData> a{sample(cfg, 8), sample(cfg, 4, "second")},
        b{sample(cfg, 3), sample(cfg, 6, "second")};
    Workbench wb(cfg, a, b);
    expect_frames(wb, 7, 2);
    wb.key(Left, 30, 160);
    expect_frames(wb, 6, 2);
    keys(wb, "b");
    wb.key(Left, 30, 160);
    expect_frames(wb, 5, 2); // focus on shorter side still moves shared cursor
    keys(wb, "g1\n");
    expect_frames(wb, 1, 1);
    keys(wb, "g7\n");
    expect_frames(wb, 7, 2);
    keys(wb, "T10\n");
    expect_frames(wb, 1, 1);
    keys(wb, "g2\n{_");
    expect_frames(wb, 1, 1);
    keys(wb, "b}");
    expect_frames(wb, 3, 2);
    keys(wb, "e");
    wb.key(Home, 30, 160);
    keys(wb, "\n");
    expect_frames(wb, 1, 1);
    keys(wb, "t");
    wb.key(End, 30, 160);
    keys(wb, "\n");
    expect_frames(wb, 7, 2);
    keys(wb, "bt");
    wb.key(Home, 30, 160);
    keys(wb, "\n");
    expect_frames(wb, 0, 0);
    wb.key(PageDown, 30, 160);
    expect_frames(wb, 7, 2);
    wb.key(PageUp, 30, 160);
    expect_frames(wb, 0, 0);
    keys(wb, "cylll");
    expect_frames(wb, 3, 2); // removed y cannot disable synchronization
    CHECK(wb.render(60, 16).plain().find("Frame 3/7") != std::string::npos);
    keys(wb, "n");
    expect_frames(wb, 3, 5);
    keys(wb, "p");
    expect_frames(wb, 3, 2);
    keys(wb, "\t\n");
    expect_frames(wb, 7, 2);
    keys(wb, "g1\n");
    auto saved = wb.save();
    a[0] = sample(cfg, 10);
    b[0] = sample(cfg, 5);
    wb.restore(saved, "case");
    expect_frames(wb, 1, 1);
    wb.key(End, 30, 160);
    saved = wb.save();
    a[0] = sample(cfg, 12);
    b[0] = sample(cfg, 7);
    wb.restore(saved, "case");
    expect_frames(wb, 11, 6);
    keys(wb, "g8\n");
    saved = wb.save();
    b[0] = sample(cfg, 15);
    wb.restore(saved, "case");
    expect_frames(wb, 8, 8); // a clamped pane must not independently follow its new end
    a.erase(a.begin());
    b.erase(b.begin());
    wb.restore(saved, "case");
    expect_frames(wb, 3, 5);
    {
        auto shared = std::make_shared<Playback>(10, a, b);
        Application left(cfg, a, shared), right(cfg, b, shared);
        const auto now = std::chrono::steady_clock::now();
        shared->toggle(0, now);
        CHECK(left.playing() && right.playing());
        shared->tick(0, now + std::chrono::milliseconds(100));
        CHECK(left.view().frame == 1 && right.view().frame == 1);
        shared->tick(0, now + std::chrono::milliseconds(400));
        CHECK(left.view().frame == 3 && right.view().frame == 4);
        shared->tick(0, now + std::chrono::hours(24));
        CHECK(left.view().frame == 3 && right.view().frame == 5 && !right.playing());
        right.key('+');
        CHECK(left.render(140, 30).plain().find("20 fps") != std::string::npos);
        left.key(' ');
        CHECK(right.view().frame == 0 && right.playing());
        right.key('t');
        CHECK(!left.playing());
    }
    {
        auto failed = a;
        failed[0].frames.clear();
        failed[0].failed = true;
        Workbench partial(cfg, failed, b);
        partial.key(Home, 30, 160);
        keys(partial, "ll");
        expect_frames(partial, 0, 2);
        partial.key(End, 30, 160);
        keys(partial, " ");
        expect_frames(partial, 0, 0);
        auto window = b;
        window[0].timeline = TimelineKind::Windowed;
        Workbench windows(cfg, a, window);
        expect_frames(windows, 0, 0);
        auto wrong = b;
        wrong[0].name = "other";
        fails([&] { Workbench mismatch(cfg, a, wrong); });
    }
    {
        std::vector<CaseData> none;
        Workbench internal(cfg, a, none);
        keys(internal, "cb");
        internal.key(Home, 30, 160);
        expect_frames(internal, 0, 0);
        keys(internal, "lll");
        expect_frames(internal, 3, 3);
    }
    std::cout << "review_v10: " << checks << " checks passed\n";
}
