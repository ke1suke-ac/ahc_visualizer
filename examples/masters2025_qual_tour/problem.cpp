#include "../../ahc_visualizer.hpp"
#include "../masters2025_qual/lib.hpp"

// Member walkthrough: run the supplied data and follow README.md. No edits are required.
struct Problem {
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId types_id = config.static_metric("種類数");
    ahcvis::StaticMetricId ores_id = config.static_metric("初期鉱石");
    ahcvis::StaticMetricId rocks_id = config.static_metric("初期岩");
    ahcvis::MetricId collected_id = config.metric("回収済");
    ahcvis::MetricId remaining_id = config.metric("残り鉱石");
    ahcvis::MetricId misplaced_id = config.metric("誤投入");
    ahcvis::MetricId removed_id = config.metric("除去岩");
    ahcvis::MetricId move_id = config.metric("移動操作");
    ahcvis::MetricId carry_id = config.metric("運ぶ操作");
    ahcvis::MetricId roll_id = config.metric("転がす操作");

    Problem() { config.score_options.format = ahcvis::MetricFormat::integer(); }

    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        const auto input = parse_input(ahcvis::read_all(in));
        if (input.N != 20 || (input.M != 1 && input.M != 3))
            throw std::invalid_argument("Masters 2025 qual expects N=20 and M=1 or 3");
        for (const auto &row : input.cs)
            if (row.size() != input.N)
                throw std::invalid_argument("Masters 2025 qual expects 20 cells in each row");
        std::size_t initial_ores = 0, initial_rocks = 0;
        for (const auto &row : input.cs)
            for (const auto v : row) {
                initial_ores += ore_rolling_detail::is_ore(v) ? 1U : 0U;
                initial_rocks += v == U'@' ? 1U : 0U;
            }
        rec.set_static(types_id, input.M);
        rec.set_static(ores_id, initial_ores);
        rec.set_static(rocks_id, initial_rocks);
        const auto parsed = parse_output(input, ahcvis::read_all(out));
        if (parsed.is_err())
            rec.reject(parsed.unwrap_err());
        const auto &actions = parsed.unwrap().out;

        ahcvis::GridOptions board;
        board.cell_width = 2;
        board.formatter = [](ahcvis::Value v, std::size_t, std::size_t) {
            const auto ch = static_cast<char32_t>(std::get<std::uint64_t>(v));
            if (ch == U'.')
                return std::string("・");
            if (ch == U'@')
                return std::string("■");
            if (ore_rolling_detail::is_ore(ch))
                return std::string("●");
            return ore_rolling_detail::encode_utf8(U'Ａ' + ch - U'A');
        };
        board.palette = {{U'a', {10, -1}}, {U'b', {13, -1}}, {U'c', {14, -1}}, {U'A', {10, -1}},
                         {U'B', {13, -1}}, {U'C', {14, -1}}, {U'@', {8, -1}}};
        board.row_summaries = {ahcvis::Summary::count_if<char32_t>(
            "鉱石", [](char32_t c) { return ore_rolling_detail::is_ore(c); })};
        board.col_summaries = board.row_summaries;
        board.row_summary_width = 6;
        board.summaries_in_cards = true;
        const auto cave = rec.add_grid("洞窟", board);
        ahcvis::GridOptions heat;
        heat.cell_width = 3;
        heat.heatmap = true;
        heat.range = std::pair{0.0, 12.0};
        heat.row_summary_width = 6;
        heat.row_summaries = {ahcvis::Summary::sum("滞在計"), ahcvis::Summary::max("最大")};
        heat.col_summaries = {ahcvis::Summary::sum("滞在計")};
        heat.summaries_in_cards = true;
        const auto heatmap = rec.add_grid("滞在回数", heat);
        const auto initial = rec.add_grid("初期配置", board);
        rec.set_static_grid(initial, input.cs);

        std::vector<std::vector<int>> visits(input.N, std::vector<int>(input.N));
        std::array<std::size_t, 3> action_counts{};
        std::size_t previous_count = 0, previous_rocks = initial_rocks;
        const auto [score, error, unused] = compute_score_details_observed(
            input, actions, [&](const auto &cells, const auto &position, std::size_t k, std::size_t count) {
                const auto turn = rec.observation_count();
                ++visits[position.first][position.second];
                std::size_t remaining = 0, rocks = 0;
                for (const auto &row : cells)
                    for (auto c : row) {
                        remaining += ore_rolling_detail::is_ore(c) ? 1U : 0U;
                        rocks += c == U'@' ? 1U : 0U;
                    }
                std::string phase = "初期", description = "Homeで開始、左右で移動。●=鉱石 ■=岩 人=現在地";
                if (turn) {
                    const auto &a = actions[turn - 1];
                    const auto type = static_cast<std::size_t>(a.type);
                    ++action_counts[type];
                    constexpr std::array<const char *, 3> names{"移動", "運ぶ", "転がす"};
                    constexpr std::array<const char *, 4> arrows{"↑", "↓", "←", "→"};
                    phase = names[type];
                    description = phase + " " + arrows[a.direction] + " / ●a=緑 b=紫 c=水色";
                }
                std::string event;
                if (!turn)
                    event = "開始";
                else if (count != previous_count)
                    event = count == k ? "全鉱石の回収完了"
                                       : "鉱石回収 " + std::to_string(count) + "/" + std::to_string(k);
                else if (rocks < previous_rocks)
                    event = "岩を除去：運搬経路を確保";
                else if (turn == actions.size())
                    event = "出力末尾";
                auto f = rec.frame();
                f.info({static_cast<std::int64_t>(turn), phase, event, turn == actions.size()});
                f.action(description);
                const double provisional =
                    count == k && turn
                        ? 1e6 * (1.0 + std::log2(1e4 / static_cast<double>(turn)))
                        : (k ? 1e6 * static_cast<double>(count) / static_cast<double>(k) : 0.0);
                f.score(ore_rolling_detail::rounded_score(provisional));
                f.set(collected_id, count);
                f.set(remaining_id, remaining);
                f.set(misplaced_id, k - remaining - count);
                f.set(removed_id, initial_rocks - rocks);
                f.set(move_id, action_counts[0]);
                f.set(carry_id, action_counts[1]);
                f.set(roll_id, action_counts[2]);
                f.grid(cave, cells);
                f.grid(heatmap, visits);
                f.marker(cave, position.first, position.second, "人", {15, 4});
                // The numeric heatmap remains visible at the current position; i reveals its marker.
                f.marker(heatmap, position.first, position.second,
                         std::to_string(visits[position.first][position.second]), {15, 4});
                rec.push(std::move(f));
                previous_count = count;
                previous_rocks = rocks;
            });
        static_cast<void>(unused);
        if (!error.empty())
            rec.reject(error);
        auto result = ahcvis::Evaluation::valid(score);
        result.message = "Homeで初期状態へ / ?で操作一覧";
        rec.finish(std::move(result));
    }
};

#ifndef AHC_VIS_TEST
int main(int argc, char **argv) {
    Problem problem;
    return ahcvis::run(argc, argv, problem.config, std::ref(problem));
}
#endif
