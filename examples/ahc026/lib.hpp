#pragma once
// Reference model of AHC026, written from the statement; not an official conversion.
#include <algorithm>
#include <istream>
#include <stdexcept>
#include <string>
#include <vector>
namespace boxes {
struct Invalid : std::runtime_error { using std::runtime_error::runtime_error; };
struct State {
    int n = 0, m = 0, next = 1, turn = 0, cost = 0;
    std::vector<std::vector<int>> stacks;
    int score() const { return std::max(1, 10000 - cost); }
};
template <class Observer> int simulate(std::istream &in, std::istream &out, Observer observer) {
    State s;
    if (!(in >> s.n >> s.m) || s.n < 1 || s.n > 200 || s.m < 1 || s.n % s.m) throw Invalid("invalid N/M");
    s.stacks.assign(static_cast<std::size_t>(s.m), std::vector<int>(static_cast<std::size_t>(s.n / s.m)));
    std::vector<bool> seen(static_cast<std::size_t>(s.n + 1));
    for (auto &stack : s.stacks) for (auto &v : stack) {
        if (!(in >> v) || v < 1 || v > s.n || seen[static_cast<std::size_t>(v)]) throw Invalid("invalid box permutation");
        seen[static_cast<std::size_t>(v)] = true;
    }
    observer(s, "初期状態", false);
    while (out >> std::ws && out.peek() != std::char_traits<char>::eof()) {
        int v = 0, destination = 0;
        if (!(out >> v >> destination) || v < s.next || v > s.n || destination < 0 || destination > s.m || s.turn >= 5000)
            throw Invalid("invalid operation");
        auto source = std::find_if(s.stacks.begin(), s.stacks.end(), [&](const auto &stack) { return std::find(stack.begin(), stack.end(), v) != stack.end(); });
        if (source == s.stacks.end()) throw Invalid("box missing");
        auto it = std::find(source->begin(), source->end(), v);
        if (!destination) {
            if (v != s.next || it + 1 != source->end()) throw Invalid("cannot remove this box");
            source->pop_back(); ++s.next;
        } else {
            s.cost += static_cast<int>(source->end() - it) + 1;
            auto &target = s.stacks[static_cast<std::size_t>(destination - 1)];
            if (&target != &*source) {
                target.insert(target.end(), it, source->end()); source->erase(it, source->end());
            }
        }
        ++s.turn;
        observer(s, destination ? "移動後" : "搬出後", !destination && (s.next - 1) % 20 == 0);
    }
    if (s.next != s.n + 1) throw Invalid("boxes remain");
    return s.score();
}
}
