#include "../support/sample_main.hpp"

// One-step survival greedy. Recompute the true distribution, then place a rock at its minimum.
int main() {
    try {
        int n = 0, m = 0;
        if (!(std::cin >> n >> m) || n != 40)
            throw std::runtime_error("expected official N=40 input");
        const auto size = static_cast<std::size_t>(n);
        std::vector<std::string> board(size);
        for (auto &row : board)
            std::cin >> row;
        auto probability = std::vector<std::vector<double>>(size, std::vector<double>(size, 0));
        for (int r = 0; r < n; ++r)
            for (int c = 0; c < n; ++c)
                if (board[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)] == '.')
                    probability[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)] = 1.0 / (n * n - m);
        for (int turn = 0; turn < n * n - m; ++turn) {
            auto next = std::vector<std::vector<double>>(size, std::vector<double>(size, 0));
            const auto at = [&](int r, int c) {
                return board[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)];
            };
            for (int r = 0; r < n; ++r)
                for (int c = 0; c < n; ++c)
                    if (at(r, c) == '.')
                        for (const auto &[dr, dc] :
                             std::array<std::pair<int, int>, 4>{{{-1, 0}, {1, 0}, {0, -1}, {0, 1}}}) {
                            int rr = r, cc = c;
                            while (rr + dr >= 0 && cc + dc >= 0 && rr + dr < n && cc + dc < n &&
                                   at(rr + dr, cc + dc) == '.') {
                                rr += dr;
                                cc += dc;
                            }
                            next[static_cast<std::size_t>(rr)][static_cast<std::size_t>(cc)] +=
                                probability[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)] / 4;
                        }
            int best = -1;
            double least = 2;
            for (int r = 0; r < n; ++r)
                for (int c = 0; c < n; ++c)
                    if (at(r, c) == '.' &&
                        next[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)] < least) {
                        least = next[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)];
                        best = r * n + c;
                    }
            std::cout << best / n << ' ' << best % n << '\n';
            board[static_cast<std::size_t>(best / n)][static_cast<std::size_t>(best % n)] = '#';
            next[static_cast<std::size_t>(best / n)][static_cast<std::size_t>(best % n)] = 0;
            probability = std::move(next);
        }
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
