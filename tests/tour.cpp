#define AHC_VIS_TEST
#include "../examples/masters2025_qual_tour/problem.cpp"
using namespace ahcvis;
using namespace ahcvis::detail;

static int checks = 0;
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        ++checks;                                                                                            \
        if (!(x))                                                                                            \
            throw std::runtime_error("tour check: " #x);                                                     \
    } while (false)

static void check_screen(const Screen &s) {
    std::istringstream input(s.plain());
    std::string row;
    int rows = 0;
    while (std::getline(input, row)) {
        CHECK(display_text(row) == row);
        CHECK(text_columns(row) == static_cast<std::size_t>(s.width));
        ++rows;
    }
    CHECK(rows == s.height);
    for (int y = 0; y < s.height; ++y)
        for (int x = 0; x < s.width; ++x) {
            const auto i = static_cast<std::size_t>(y * s.width + x);
            if (s.pixels[i].columns == 0)
                CHECK(x > 0 && s.pixels[i - 1].columns == 2);
            if (s.pixels[i].columns == 2)
                CHECK(x + 1 < s.width && s.pixels[i + 1].columns == 0);
        }
}
int main(int argc, char **argv) {
    const auto args = arguments(argc, argv);
    if (args.size() == 4 && args[0] == "--verify") {
        Problem p;
        p.config.save_every = positive(path_text(args[3]));
        Budget budget{0, 512 * 1024 * 1024};
        auto c = load_case(p.config, {"verify", args[1], args[2]}, p, budget);
        CHECK(!c.failed && c.complete && c.evaluation.validity == Evaluation::Validity::Valid);
        const auto scalar = [](const Frame &f, std::size_t i) { return number(f.scalars[i]); };
        const auto k = number(c.static_scalars[p.ores_id.value]);
        const auto initial_rocks = number(c.static_scalars[p.rocks_id.value]);
        CHECK(c.grids.size() == 3 && c.static_scalars.size() == 3);
        for (const auto &f : c.frames) {
            CHECK(f.info.turn == static_cast<std::int64_t>(f.source_index));
            CHECK(f.scalars.size() == 7);
            CHECK(scalar(f, 0) + scalar(f, 1) + scalar(f, 2) == k);
            CHECK(scalar(f, 4) + scalar(f, 5) + scalar(f, 6) == static_cast<double>(f.source_index));
            double visits = 0, ores = 0, rocks = 0;
            const auto &board = *f.grids[0];
            const auto &heat = *f.grids[1];
            for (std::size_t r = 0; r < board.height; ++r) {
                double row_ores = 0, row_visits = 0;
                for (std::size_t col = 0; col < board.width; ++col) {
                    const auto ch = static_cast<char32_t>(number(board.at(r, col)));
                    row_ores += ore_rolling_detail::is_ore(ch) ? 1 : 0;
                    rocks += ch == U'@' ? 1 : 0;
                    row_visits += number(heat.at(r, col));
                }
                CHECK(number(board.row_summaries[r].value) == row_ores);
                CHECK(number(heat.row_summaries[r].value) == row_visits);
                ores += row_ores;
                visits += row_visits;
            }
            CHECK(ores == scalar(f, 1) && rocks + scalar(f, 3) == initial_rocks);
            CHECK(visits == static_cast<double>(f.source_index + 1));
            CHECK(f.markers.size() == 2);
            const auto &player = f.markers[0];
            const auto &counter = f.markers[1];
            CHECK(player.grid.value == 0 && player.text == "人");
            CHECK(counter.grid.value == 1 && player.row == counter.row && player.col == counter.col);
            CHECK(counter.text == format(heat.at(player.row, player.col)));
        }
        CHECK(scalar(c.frames.back(), 0) == k && scalar(c.frames.back(), 1) == 0);
        CHECK(compare(c.evaluation.score, c.frames.back().score) == 0);
        std::cout << format(c.evaluation.score) << '\t' << c.frames.back().source_index << '\t'
                  << c.frames.size() << '\n';
        return 0;
    }
    if (argc == 2 && std::string_view(argv[1]) == "--symbol-map") {
        for (char32_t c = 0x80; c < 0x10000; ++c) {
            const auto narrow = glyph_columns(c);
            const TextWidthScope scope(2);
            std::cout << static_cast<std::uint32_t>(c) << ' ' << narrow << ' ' << glyph_columns(c) << '\n';
        }
        return 0;
    }
    for (int width : {1, 2}) {
        const TextWidthScope scope(width);
        for (char32_t c : std::u32string(U"○●◎◯□■△▲▽▼◇◆←→↑↓↔↕⇒⇔─│┌┐└┘┼━┃①②※…×÷±≤≥≠∞√∑∫★☆℃"))
            CHECK(glyph_columns(c) == width);
        for (char32_t c : std::u32string(U"㈱㈲㈳㊤㊥㊦㊧㊨㎜㎝㎞㎡㎥㎏㉑㊿日あアＡ〇"))
            CHECK(glyph_columns(c) == 2);
        for (char32_t c : std::u32string(U"¥✓✔✕✖−⇐©"))
            CHECK(glyph_columns(c) == 1);
        for (char32_t c : std::u32string(U"😀🚀🔴🟢\u3099\u0301\uFE0F\u200D\u202E\u00AD\u0378"))
            CHECK(glyph_columns(c) == 0 && codepoint(c).starts_with("U+"));
        CHECK(display_text("○→㈱✓日本語") == "○→㈱✓日本語");
        CHECK(text_columns("○→㈱✓日本語") == static_cast<std::size_t>(2 * width + 9));
        CHECK(clip_text("○A", 1) == (width == 1 ? "○" : ""));
        Screen s(9, 2);
        for (int x = -1; x < 10; ++x) {
            s.put(x, 0, "○日→");
            s.put(x, 1, "─│ABC");
            check_screen(s);
        }
        {
            const TextWidthScope nested(3 - width);
            CHECK(glyph_columns(U'○') == 3 - width);
        }
        CHECK(glyph_columns(U'○') == width);
        try {
            const TextWidthScope invalid(0);
            CHECK(false);
        } catch (const std::invalid_argument &) {
        }
        CHECK(glyph_columns(U'○') == width);
    }
    CHECK(glyph_columns(U'○') == 1);
    for (const char *value : {"0", "3", "-1", "one"}) {
        AppConfig c;
        try {
            static_cast<void>(parse_options({"in", "out", "--ambiguous-width", value}, c));
            CHECK(false);
        } catch (const std::invalid_argument &) {
        }
    }
    AppConfig c;
    static_cast<void>(parse_options({"in", "out", "--ambiguous-width", "2"}, c));
    CHECK(c.ambiguous_width == 2);

    Problem p;
    for (std::size_t columns : {19U, 21U}) {
        std::string malformed = "20 1\n";
        for (int row = 0; row < 20; ++row)
            malformed += std::string(columns, '.') + '\n';
        CaseData invalid;
        Budget memory{0, 1024 * 1024};
        Recorder recorder(p.config, invalid, memory);
        std::istringstream in(malformed), out;
        try {
            p(in, out, recorder);
            CHECK(false);
        } catch (const std::invalid_argument &error) {
            CHECK(std::string(error.what()).find("20 cells") != std::string::npos);
        }
    }
    const auto root = std::filesystem::path(__FILE__).parent_path().parent_path();
    const auto data = root / "examples/masters2025_qual_tour/data";
    const auto name = "00_C_seed0.txt";
    Budget budget{0, 512 * 1024 * 1024};
    std::vector<CaseData> a{load_case(p.config, {name, data / "in" / name, data / "out" / name}, p, budget)};
    std::vector<CaseData> b{
        load_case(p.config, {name, data / "in" / name, data / "out_b" / name}, p, budget)};
    CHECK(!a[0].failed && !b[0].failed && a[0].complete && b[0].complete);
    CHECK(a[0].frames.size() == 1368 && b[0].frames.size() == 1310);
    CHECK(a[0].grids.size() == 3 && a[0].static_scalars.size() == 3);
    CHECK(a[0].frames[0].scalars.size() == 7);
    CHECK(number(a[0].frames.back().scalars[0]) == 40 && number(b[0].frames.back().scalars[0]) == 40);
    CHECK(compare(a[0].evaluation.score, a[0].frames.back().score) == 0);
    CHECK(compare(b[0].evaluation.score, b[0].frames.back().score) == 0);
    finalize_layout(a, {});
    finalize_layout(b, {});
    for (int width : {1, 2}) {
        const TextWidthScope scope(width);
        Workbench ui(p.config, a, b);
        ui.key(Home, 48, 160);
        for (int grid = 0; grid < 3; ++grid) {
            for (auto [w, h] : {std::pair{41, 12}, {60, 20}, {83, 16}, {160, 48}})
                check_screen(ui.render(w, h));
            CHECK(ui.view(0).grid == ui.view(1).grid);
            ui.key(']', 48, 160);
        }
        ui.key('t', 48, 160);
        check_screen(ui.render(160, 48));
        ui.key('b', 48, 160);
        check_screen(ui.render(160, 48));
        CHECK(ui.render(160, 48).plain().find("focus=B/right") != std::string::npos);
        ui.key(Escape, 48, 160);
        ui.key('\t', 48, 160);
        check_screen(ui.render(160, 48));
    }
    std::cout << "tour: " << checks << " checks passed\n";
}
