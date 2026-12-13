#pragma once
// Standalone probability reference model from the AHC050 statement.
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
namespace ice {
struct RuleError : std::runtime_error {
    using std::runtime_error::runtime_error;
};
struct State {
    std::vector<std::string> board;
    std::vector<std::vector<double>> probability; // unconditional; sum is survival probability
    double survival = 1, expected = 0;
};
template <class Observer> std::int64_t simulate(std::istream &in, std::istream &out, Observer observe) {
    int n = 0, m = 0;
    if (!(in >> n >> m) || n < 2 || n > 100 || m < 0 || m >= n * n - 1)
        throw RuleError("invalid dimensions");
    const auto size = static_cast<std::size_t>(n);
    State state;
    state.board.resize(size);
    int rocks = 0;
    for (auto &row : state.board) {
        if (!(in >> row) || row.size() != size)
            throw RuleError("bad board");
        for (char c : row) {
            if (c != '.' && c != '#')
                throw RuleError("bad cell");
            rocks += c == '#';
        }
    }
    if (rocks != m)
        throw RuleError("rock count mismatch");
    state.probability.assign(size, std::vector<double>(size));
    for (std::size_t r = 0; r < size; ++r)
        for (std::size_t c = 0; c < size; ++c)
            if (state.board[r][c] == '.')
                state.probability[r][c] = 1.0 / static_cast<double>(n * n - m);
    observe(state);
    std::size_t turn = 0;
    int row = 0, col = 0;
    while (out >> row) {
        if (!(out >> col) || row < 0 || col < 0 || row >= n || col >= n ||
            state.board[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] != '.')
            throw RuleError("invalid rock position");
        auto next = std::vector<std::vector<double>>(size, std::vector<double>(size));
        for (std::size_t r = 0; r < size; ++r)
            for (std::size_t c = 0; c < size; ++c) {
                if (state.board[r][c] == '#')
                    continue;
                for (const auto &[dr, dc] :
                     std::array<std::pair<int, int>, 4>{{{-1, 0}, {1, 0}, {0, -1}, {0, 1}}}) {
                    int nr = static_cast<int>(r), nc = static_cast<int>(c);
                    while (
                        nr + dr >= 0 && nc + dc >= 0 && nr + dr < n && nc + dc < n &&
                        state.board[static_cast<std::size_t>(nr + dr)][static_cast<std::size_t>(nc + dc)] !=
                            '#') {
                        nr += dr;
                        nc += dc;
                    }
                    next[static_cast<std::size_t>(nr)][static_cast<std::size_t>(nc)] +=
                        state.probability[r][c] / 4;
                }
            }
        next[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] = 0;
        state.probability = std::move(next);
        state.board[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] = '#';
        state.survival = 0;
        for (const auto &line : state.probability)
            for (double p : line)
                state.survival += p;
        state.expected += state.survival;
        ++turn;
        observe(state);
    }
    if (!out.eof() || turn != static_cast<std::size_t>(n * n - m))
        throw RuleError("output must list every empty cell");
    return std::llround(1e6 * state.expected / static_cast<double>(n * n - m - 1));
}
} // namespace ice
