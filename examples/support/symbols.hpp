#pragma once
#include "../../ahc_visualizer.hpp"

// Fixed display checks shared by the Japanese example and the team walkthrough.
namespace samples {
inline void add_symbol_grids(ahcvis::Recorder &rec) {
    const auto chars = [&](std::string name, int width, std::vector<std::u32string> rows) {
        std::size_t columns = 0;
        for (const auto &row : rows)
            columns = std::max(columns, row.size());
        for (auto &row : rows)
            row.resize(columns, U' ');
        ahcvis::GridOptions options;
        options.cell_width = width;
        rec.set_static_grid(rec.add_grid(std::move(name), options), rows);
    };
    chars("記号一覧（対応）", 4,
          {U"-|+=_:/\\", U"－｜＋＝＿：／＼", U"、。・：；！？ー", U"「」『』【】（）", U"〈〉《》〔〕［］",
           U"｛｝＜＞〜～〇〓", U"＃＠＊％＆￥＄〒", U"｡｢｣､･ｰﾞﾟ", U"^>v<oOX*", U"上右下左丸点壁道",
           U"()[]{}<>", U"@#!?%&~;", U",.'\"$   ", U"々〃〆゛゜　  ", U"㈱㈲㈳㊤㊥㊦㊧㊨",
           U"㎜㎝㎞㎡㎥㎏㉑㊿"});
    chars("記号一覧（幅1/2）", 4,
          {U"─│┌┐└┘┼━", U"←→↑↓↔↕⇒⇔", U"○●◎◯□■△▲", U"×÷±≤≥≠∞√", U"※…‥①②③★☆", U"├┤┬┴┃┏┓┗", U"┛╋═║╔╗╚╝",
           U"╬╭╮╰╯▽▼◇", U"◆∑∫―—–∼·", U"•℃№ⅠⅡⅢⅣⅨ"});
    chars("記号一覧（1列）", 4, {U"✓✔✕✖¥−⇐©"});

    const auto lines = [&](std::string name, const std::vector<std::string> &text) {
        ahcvis::GridOptions options;
        options.cell_width = 36;
        options.coordinates = false;
        options.set_cell_formatter<std::string>([](const auto &line) { return line; });
        std::vector<std::vector<std::string>> rows;
        for (const auto &line : text)
            rows.push_back({line});
        rec.set_static_grid(rec.add_grid(std::move(name), options), rows);
    };
    lines("文字幅の確認", {"ASCII |12345678|", "日本語|日本語幅|", "幅１用|○●△▲□■←→|", "幅２用|○●△▲|",
                           "上２行と幅１用または幅２用の右端を比較"});
    chars("記号一覧（コード表記）", 10, {U"😀🚀🔴🟢", U"\u3099\u0301\uFE0F\u200D"});
    lines("罫線の例", {"+-------+", "| ..@.. |", "+---+---+", "| < | > |", "+---+---+", "┌───────┐",
                       "│○→●←○→●│", "└───────┘"});
}
} // namespace samples
