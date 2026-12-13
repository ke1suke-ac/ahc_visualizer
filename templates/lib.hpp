#pragma once
// 練習用の配布ライブラリ役。実際のコンテストでは、その問題のlib.hppに置き換える。
#include <istream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
namespace practice {
struct State {
    std::vector<std::string> board;
    int row = 0, col = 0, steps = 0;
};
struct Invalid : std::runtime_error {
    using std::runtime_error::runtime_error;
};
template <class Observer> int simulate_observed(std::istream &in, std::istream &out, Observer observe) {
    int height = 0, width = 0;
    if (!(in >> height >> width) || height < 1 || width < 1 || height > 100 || width > 100)
        throw Invalid("invalid size");
    State state;
    state.board.resize(static_cast<std::size_t>(height));
    for (auto &row : state.board) {
        if (!(in >> row) || row.size() != static_cast<std::size_t>(width))
            throw Invalid("invalid board");
        if (row.find_first_not_of(".#") != std::string::npos)
            throw Invalid("invalid board cell");
    }
    if (state.board[0][0] == '#')
        throw Invalid("initial position is blocked");
    observe(state); // 初期状態
    std::string move;
    while (out >> move) {
        if (state.steps == std::numeric_limits<int>::max())
            throw Invalid("too many actions");
        int row = state.row, col = state.col;
        if (move == "U")
            --row;
        else if (move == "D")
            ++row;
        else if (move == "L")
            --col;
        else if (move == "R")
            ++col;
        else
            throw Invalid("invalid action");
        if (row < 0 || col < 0 || row >= height || col >= width ||
            state.board[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] == '#')
            throw Invalid("invalid position");
        state.row = row;
        state.col = col;
        ++state.steps;
        observe(state); // 正常な操作が完了した直後
    }
    if (out.bad() || !out.eof())
        throw Invalid("output read failed");
    return state.steps;
}
} // namespace practice
