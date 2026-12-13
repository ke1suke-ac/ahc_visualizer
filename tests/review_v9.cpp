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
template <class F> void fails(F &&f) {
    bool caught = false;
    try {
        f();
    } catch (const std::exception &) {
        caught = true;
    }
    CHECK(caught);
}
static CaseData sample(AppConfig &config, std::string name, int n = 3) {
    CaseData data;
    data.name = std::move(name);
    Budget budget{0, 1 << 20};
    Recorder rec(config, data, budget);
    for (int i = 0; i < n; ++i) {
        auto f = rec.frame();
        f.score(i);
        rec.push(std::move(f));
    }
    rec.finish(Evaluation::valid(n));
    data.complete = true;
    return data;
}
template <class App> void keys(App &app, std::string_view text) {
    for (char c : text)
        app.key(c, 30, 120);
}
struct BrokenBuffer : std::streambuf {
    std::streamsize xsgetn(char *, std::streamsize) override { throw std::runtime_error("disk error"); }
};
int main() {
    AppConfig config;
    const auto metric = config.metric("count");
    {
        Budget budget{0, 1 << 20};
        CaseData data;
        Recorder rec(config, data, budget);
        auto f = rec.frame();
        f.score(17);
        fails([&] { f.score(std::numeric_limits<double>::quiet_NaN()); });
        rec.push(std::move(f));
        CHECK(std::get<std::int64_t>(data.frames[0].score) == 17);
        fails([&] { f.path(GridId{0}, std::vector<CellPosition>{}); });
        auto pending = rec.frame();
        rec.finish(Evaluation::valid(17));
        fails([&] { pending.set(metric, 1); });
        fails([&] { pending.score(1); });
        fails([&] { pending.path(GridId{0}, std::vector<CellPosition>{}); });
        fails([&] { rec.reject("closed"); });
    }
    fails([] { padded_options<int>(std::function<std::string(int)>{}); });
    fails([] { padded_options<int>(static_cast<std::string (*)(int)>(nullptr)); });
    {
        int board[2][3]{{1, 2, 3}, {4, 5, 6}};
        auto rows = padded_rows(board, 3, 4, Align::End);
        auto columns = padded_columns(board, 4, 3);
        CHECK(*rows[1][3] == 6 && !rows[1][0]);
        CHECK(*columns[3][0] == 1 && !columns[0][0]);
        Budget budget{0, 1 << 20};
        CaseData data;
        Recorder rec(config, data, budget);
        auto f = rec.frame();
        f.grid(board);
        rec.push(std::move(f));
        board[0][0] = 100;
        CHECK(number(grid_at(data, data.frames[0], 0)->at(0, 0)) == 1);
        rec.finish(Evaluation::valid(1));
    }
    {
        using Cell = std::tuple<int, bool>;
        Cell board[1][2]{{Cell{5, true}, Cell{7, false}}};
        GridOptions options;
        options.set_cell_formatter<Cell>([](const Cell &v) { return std::to_string(std::get<0>(v)); });
        Budget budget{0, 1 << 20};
        CaseData data;
        Recorder rec(config, data, budget);
        auto id = rec.add_grid("cells", options);
        auto f = rec.frame();
        f.grid(id, board);
        rec.push(std::move(f));
        rec.finish(Evaluation::valid(0));
        CHECK(grid_text(*grid_at(data, data.frames[0], 0), data.grids[0], 0, 1) == "7");
    }
    {
        int down[1][3]{{0, 1, 0}}, right[2][2]{{1, 0}, {0, 1}};
        auto walls = WallGrid::from_down_right(down, right);
        CHECK(walls.height == 2 && walls.width == 3 && walls.down[1] == 1);
        BrokenBuffer buffer;
        std::istream input(&buffer);
        fails([&] { read_all(input); });
        std::istringstream empty;
        CHECK(read_all(empty).empty());
        const std::string bytes("a\0b", 3);
        std::istringstream raw(bytes);
        CHECK(read_all(raw) == bytes);
    }
    {
        const auto root =
            std::filesystem::temp_directory_path() /
            ("ahcvis-v9-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        std::filesystem::create_directory(root);
        std::ofstream(root / "in");
        std::ofstream(root / "out");
        Budget budget{0, 1 << 20};
        auto build = [](auto &, auto &, Recorder &r) {
            auto f = r.frame();
            r.push(std::move(f));
            r.finish(Evaluation::valid(42));
            throw std::runtime_error("after finish");
        };
        auto result = load_case(config, CaseFiles{"case", root / "in", root / "out"}, build, budget);
        std::filesystem::remove_all(root);
        CHECK(result.failed && !result.complete &&
              result.evaluation.validity == Evaluation::Validity::Unknown &&
              missing(result.evaluation.score));
    }
    // Extreme signed/unsigned differences and comparisons to floating-point values.
    CHECK(ScoreDifference::between(std::int64_t{INT64_MIN}, std::int64_t{INT64_MIN}).text() == "0");
    CHECK(ScoreDifference::between(std::int64_t{INT64_MIN}, std::int64_t{-1}).text() ==
          "9223372036854775807");
    CHECK(ScoreDifference::between(std::int64_t{INT64_MIN}, std::int64_t{0}).text() == "9223372036854775808");
    CHECK(ScoreDifference::between(std::int64_t{INT64_MIN}, std::int64_t{INT64_MAX}).text() ==
          "18446744073709551615");
    CHECK(ScoreDifference::between(std::int64_t{INT64_MIN}, std::uint64_t{UINT64_MAX}).text() ==
          "27670116110564327423");
    CHECK(ScoreDifference::between(std::int64_t{-1}, std::int64_t{INT64_MIN}).text() ==
          "-9223372036854775807");
    CHECK(ScoreDifference::between(std::int64_t{-1}, std::int64_t{-1}).text() == "0");
    CHECK(ScoreDifference::between(std::int64_t{-1}, std::int64_t{0}).text() == "1");
    CHECK(ScoreDifference::between(std::int64_t{-1}, std::int64_t{INT64_MAX}).text() ==
          "9223372036854775808");
    CHECK(ScoreDifference::between(std::int64_t{-1}, std::uint64_t{UINT64_MAX}).text() ==
          "18446744073709551616");
    CHECK(ScoreDifference::between(std::int64_t{0}, std::int64_t{INT64_MIN}).text() ==
          "-9223372036854775808");
    CHECK(ScoreDifference::between(std::int64_t{0}, std::int64_t{-1}).text() == "-1");
    CHECK(ScoreDifference::between(std::int64_t{0}, std::int64_t{0}).text() == "0");
    CHECK(ScoreDifference::between(std::int64_t{0}, std::int64_t{INT64_MAX}).text() == "9223372036854775807");
    CHECK(ScoreDifference::between(std::int64_t{0}, std::uint64_t{UINT64_MAX}).text() ==
          "18446744073709551615");
    CHECK(ScoreDifference::between(std::int64_t{INT64_MAX}, std::int64_t{INT64_MIN}).text() ==
          "-18446744073709551615");
    CHECK(ScoreDifference::between(std::int64_t{INT64_MAX}, std::int64_t{-1}).text() ==
          "-9223372036854775808");
    CHECK(ScoreDifference::between(std::int64_t{INT64_MAX}, std::int64_t{0}).text() ==
          "-9223372036854775807");
    CHECK(ScoreDifference::between(std::int64_t{INT64_MAX}, std::int64_t{INT64_MAX}).text() == "0");
    CHECK(ScoreDifference::between(std::int64_t{INT64_MAX}, std::uint64_t{UINT64_MAX}).text() ==
          "9223372036854775808");
    CHECK(ScoreDifference::between(std::uint64_t{UINT64_MAX}, std::int64_t{INT64_MIN}).text() ==
          "-27670116110564327423");
    CHECK(ScoreDifference::between(std::uint64_t{UINT64_MAX}, std::int64_t{-1}).text() ==
          "-18446744073709551616");
    CHECK(ScoreDifference::between(std::uint64_t{UINT64_MAX}, std::int64_t{0}).text() ==
          "-18446744073709551615");
    CHECK(ScoreDifference::between(std::uint64_t{UINT64_MAX}, std::int64_t{INT64_MAX}).text() ==
          "-9223372036854775808");
    CHECK(ScoreDifference::between(std::uint64_t{UINT64_MAX}, std::uint64_t{UINT64_MAX}).text() == "0");
    {
        auto max = ScoreDifference::between(std::int64_t{INT64_MIN}, std::uint64_t{UINT64_MAX});
        CHECK(max.compare_real(std::ldexp(1.0L, 65)) < 0);
        CHECK(max.compare_real(std::ldexp(1.0L, 64)) > 0);
        CHECK(ScoreDifference::between(0.0, 0.5).compare_to(ScoreDifference::between(0, 1)) < 0);
        CHECK(ScoreDifference::between(0, -1).compare_real(-0.5L) < 0);
        CHECK(ScoreDifference::between(0, 0).compare_real(-0.5L) > 0);
        CHECK(max.compare_real(std::numeric_limits<long double>::infinity()) < 0);
    }
    std::vector<CaseData> a{sample(config, "a"), sample(config, "b")}, b = a, none;
    a[0].evaluation = Evaluation::valid(INT64_MIN);
    a[1].evaluation = Evaluation::valid(INT64_MIN);
    b[0].evaluation = Evaluation::valid(UINT64_MAX - 3);
    b[1].evaluation = Evaluation::valid(UINT64_MAX - 2);
    {
        Workbench wb(config, a, b);
        keys(wb, "\tsdiff\n");
        wb.key(Home, 30, 120);
        CHECK(wb.selected() == 1);
        keys(wb, "m");
        auto text = wb.render(40, 30).plain();
        CHECK(text.find("27670116110564327421") != std::string::npos);
        CHECK(!wb.can_reload());
        keys(wb, "m?");
        CHECK(wb.render(100, 30).plain().find("A/B CASES") != std::string::npos);
        keys(wb, "?");
        keys(wb, "/nomatch\n\n");
        CHECK(wb.render(100, 30).plain().find("No cases match") != std::string::npos);
        keys(wb, "/\n\n");
        keys(wb, "c");
        wb.key(Home, 30, 120);
        keys(wb, "l");
        CHECK(wb.view(0).frame == 1 && wb.view(1).frame == 1); // linked even with one pane visible
    }
    {
        Workbench wb(config, a, none);
        keys(wb, "+\t/b\nsv\n"); // invalid sort must not discard filter
        CHECK(wb.selected() == 1 && wb.can_reload());
        keys(wb, "v");
        const auto saved = wb.save();
        a[1] = sample(config, "b", 6);
        wb.restore(saved, "b");
        CHECK(wb.selected() == 1 && wb.view(0).frame == 5);
        auto text = wb.render(120, 30).plain();
        CHECK(text.find("Cases 1 filter=0  search=b grid=") != std::string::npos);
        keys(wb, "\t");
        CHECK(wb.render(120, 30).plain().find("20 fps") != std::string::npos);
        keys(wb, "\t/nomatch\n\n");
        CHECK(wb.render(120, 30).plain().find("No cases match") != std::string::npos);
    }
    {
        Workbench wb(config, a, none);
        wb.key(Home, 30, 120);
        keys(wb, "l");
        auto saved = wb.save();
        a[0] = sample(config, "a", 9);
        wb.restore(saved, "a");
        CHECK(wb.view(0).frame == 1);
        a.erase(a.begin());
        wb.restore(saved, "a");
        CHECK(wb.selected() == 0 && wb.view(0).frame < a[0].frames.size());
    }
    {
        config.score_options.larger_is_better = false;
        a = {sample(config, "a"), sample(config, "b")};
        b = a;
        b[0].evaluation = Evaluation::valid(10);
        b[1].evaluation = Evaluation::valid(1);
        Workbench wb(config, a, b);
        keys(wb, "\tsb\n");
        wb.key(Home, 30, 120);
        CHECK(wb.selected() == 1);
        a[0].failed = true;
        b[1].failed = true;
        auto saved = wb.save();
        wb.restore(saved, "a");
        keys(wb, "sdiff desc\n");
        wb.key(Home, 30, 120);
        CHECK(wb.selected() == 0);
    }
    std::cout << "review_v9: " << checks << " checks passed\n";
}
