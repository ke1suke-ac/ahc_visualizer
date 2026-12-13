#include "../support/sample_main.hpp"

// Supply/demand greedy: collect nearby positive soil, then unload at nearby deficits.
int main() {
    try {
        int n = 0;
        if (!(std::cin >> n) || n != 20)
            throw std::runtime_error("expected official N=20 input");
        std::vector<std::int64_t> height(static_cast<std::size_t>(n * n));
        for (auto &v : height)
            if (!(std::cin >> v))
                throw std::runtime_error("bad input");
        int row = 0, col = 0;
        std::int64_t load = 0;
        while (std::any_of(height.begin(), height.end(), [](auto h) { return h != 0; })) {
            int best = -1;
            double cost = 1e100;
            for (int v = 0; v < n * n; ++v) {
                const auto h = height[static_cast<std::size_t>(v)];
                if ((load > 0 && h >= 0) || (load == 0 && h <= 0))
                    continue;
                const auto amount = load > 0 ? std::min(load, -h) : h;
                const double merit = static_cast<double>(std::abs(row - v / n) + std::abs(col - v % n) + 1) /
                                     std::sqrt(static_cast<double>(amount));
                if (merit < cost) {
                    cost = merit;
                    best = v;
                }
            }
            if (best < 0)
                throw std::runtime_error("unbalanced heights");
            while (row != best / n) {
                std::cout << (row < best / n ? 'D' : 'U') << '\n';
                row += row < best / n ? 1 : -1;
            }
            while (col != best % n) {
                std::cout << (col < best % n ? 'R' : 'L') << '\n';
                col += col < best % n ? 1 : -1;
            }
            auto &h = height[static_cast<std::size_t>(best)];
            if (h > 0) {
                std::cout << '+' << h << '\n';
                load += h;
                h = 0;
            } else {
                const auto amount = std::min(load, -h);
                std::cout << '-' << amount << '\n';
                h += amount;
                load -= amount;
            }
        }
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
