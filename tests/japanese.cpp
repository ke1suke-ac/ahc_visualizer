#include "../ahc_visualizer.hpp"
#define AHC_VIS_TEST
#include "../examples/japanese/problem.cpp"
#include <cassert>
using namespace ahcvis;
using namespace ahcvis::detail;
static int checks = 0;
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        ++checks;                                                                                            \
        if (!(x))                                                                                            \
            throw std::runtime_error("Japanese check failed: " #x);                                          \
    } while (false)
static void valid_screen(const Screen &s) {
    std::istringstream lines(s.plain());
    std::string line;
    int rows = 0;
    while (std::getline(lines, line)) {
        CHECK(display_text(line) == line);
        CHECK(text_columns(line) == static_cast<std::size_t>(s.width));
        ++rows;
    }
    CHECK(rows == s.height);
    for (int y = 0; y < s.height; ++y)
        for (int x = 0; x < s.width; ++x) {
            const auto &p = s.pixels[static_cast<std::size_t>(y * s.width + x)];
            if (p.columns == 0)
                CHECK(x > 0 && s.pixels[static_cast<std::size_t>(y * s.width + x - 1)].columns == 2);
            if (p.columns == 2)
                CHECK(x + 1 < s.width &&
                      s.pixels[static_cast<std::size_t>(y * s.width + x + 1)].columns == 0);
        }
}
int main(int argc, char **argv) {
    if (argc > 1) {
        // PTY fixture: exercise Painter overwrites independently of application layout.
        Utf8Output encoding;
        Terminal terminal;
        Painter painter;
        Screen s(12, 3);
        s.put(0, 0, "日本語ABC");
        painter.draw(s);
        while (terminal.read_key(100) == None) {
        }
        s.put(1, 0, "X");
        s.put(2, 0, "あ");
        painter.draw(s);
        while (terminal.read_key(100) == None) {
        }
        s.put(0, 0, "ABCDEFGHIJKL");
        painter.draw(s);
        while (terminal.read_key(100) == None) {
        }
        static_cast<void>(argv);
        return 0;
    }
    CHECK(display_text("A日本語ｶﾅ１２。") == "A日本語ｶﾅ１２。");
    CHECK(text_columns("A日本語ｶﾅ１２。") == 15);
    CHECK(codepoint(U'日') == "日" && codepoint(U'𠮷') == "𠮷");
    CHECK(codepoint(U'→') == "→" && codepoint(U'😀') == "U+1F600");
    CHECK(display_text("か\xE3\x82\x99") == "かU+3099"); // Uncombined dakuten is explicit.
    CHECK(display_text("\x1B[2J\n\t") == "\\x1B[2J\\x0A\\x09");
    for (const auto &bad :
         {std::string("\xC0\xAF"), std::string("\xED\xA0\x80"), std::string("\xF4\x90\x80\x80"),
          std::string("\xE6\x97"), std::string("\x80"), std::string("\0", 1)}) {
        const auto safe = display_text(bad);
        CHECK(safe == ascii(bad));
        CHECK(display_text(safe) == safe);
    }
    CHECK(fit("日本語", 5) == "日本~");
    CHECK(fit("日本語", 4) == "日~ ");
    CHECK(fit("日本語", 4, true) == " 日~");
    CHECK(fit("日", 1) == "~");
    CHECK(fit("日", 4) == "日  ");
    CHECK(clip_text("日A", 1).empty() && clip_text("日A", 2) == "日");
    CHECK((wrapped({"日A本B", ""}, 3) == std::vector<std::string>{"日A", "本B", ""}));
    CHECK((wrapped({"日本A"}, 1) == std::vector<std::string>{"~", "~", "A"}));
    Screen s(8, 2);
    s.put(0, 0, "日本語A");
    valid_screen(s);
    s.put(1, 0, "x");
    CHECK(s.plain().starts_with(" x本語A "));
    s.put(2, 0, "y");
    CHECK(s.plain().starts_with(" xy 語A "));
    s.put(3, 0, "道");
    CHECK(s.plain().starts_with(" xy道 A "));
    valid_screen(s);
    s.put(7, 0, "壁");
    CHECK(s.pixels[7].ch == U' ');
    valid_screen(s);
    s.put(-1, 1, "日A");
    CHECK(s.pixels[8].ch == U' ' && s.pixels[9].ch == U'A');
    // Repeated overlapping full/half-width writes must keep every row well formed.
    for (int x = -2; x < 10; ++x) {
        s.put(x, 1, x % 2 ? "道ABC" : "xy壁");
        valid_screen(s);
    }
    Problem p;
    CaseData data;
    Budget budget{0, 1024 * 1024};
    Recorder rec(p.config, data, budget);
    std::istringstream in("2 2\n..\n.#\n"), out("R L D U");
    p(in, out, rec);
    CHECK(data.frames.size() == 5 && data.evaluation.message == "探索完了");
    CHECK(grid_text(*data.grids[0].fixed, data.grids[0], 1, 1) == "壁");
    CHECK(grid_text(*data.frames.back().grids[1], data.grids[1], 0, 0) == "訪問\n3");
    data.name = "0000_日本語.txt";
    std::vector<CaseData> cases{std::move(data)};
    finalize_layout(cases, Options{});
    Application app(p.config, cases);
    for (auto [w, h] : {std::pair{100, 30}, {61, 20}, {41, 12}, {79, 25}}) {
        auto screen = app.render(w, h);
        valid_screen(screen);
        CHECK(screen.plain().find("0000_日本語.txt") != std::string::npos);
        app.key('m');
        valid_screen(app.render(w, h));
        app.key(Escape);
        app.key(']');
        valid_screen(app.render(w, h));
        app.key('\t');
        valid_screen(app.render(w, h));
        app.key('v');
        valid_screen(app.render(w, h));
        app.key('\t');
    }
    std::cout << "Japanese: " << checks << " checks passed\n";
}
