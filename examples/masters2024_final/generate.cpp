#include "lib.original.hpp"
#include "../support/sample_main.hpp"

// OFFLINE demonstration: observes the true current position/velocity.
// It does not look ahead at future winds. This is not an interactive contest submission.
void solve(const Input &input, std::ostream &out) {
    const auto free_segment = [&](P a, P b) {
        if (std::abs(b.x) >= 100000 || std::abs(b.y) >= 100000)
            return false;
        for (const auto &[x1, y1, x2, y2] : input.walls)
            if (P::crs_ss({a, b}, {P(static_cast<double>(x1), static_cast<double>(y1)),
                                   P(static_cast<double>(x2), static_cast<double>(y2))}))
                return false;
        return true;
    };
    const auto length = [](P a) { return std::sqrt(a.abs2()); };
    std::vector<P> nodes;
    for (const auto &[x, y] : input.ps)
        nodes.emplace_back(static_cast<double>(x), static_cast<double>(y));
    for (const auto &[x1, y1, x2, y2] : input.walls)
        for (const auto &[x, y] : std::array<std::pair<std::int64_t, std::int64_t>, 2>{{{x1, y1}, {x2, y2}}})
            for (int radius : {1500, 5000})
                for (int dx : {-1, 0, 1})
                    for (int dy : {-1, 0, 1}) {
                        if (dx == 0 && dy == 0)
                            continue;
                        P p(static_cast<double>(x + dx * radius), static_cast<double>(y + dy * radius));
                        if (std::abs(p.x) < 99500 && std::abs(p.y) < 99500 && free_segment(p, p))
                            nodes.push_back(p);
                    }
    using Edge = std::pair<std::size_t, double>;
    std::vector<std::vector<Edge>> graph(nodes.size());
    for (std::size_t i = 0; i < nodes.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (free_segment(nodes[i], nodes[j])) {
                const auto distance = length(nodes[i] - nodes[j]);
                graph[i].emplace_back(j, distance);
                graph[j].emplace_back(i, distance);
            }
    Sim sim(input);
    std::vector<double> distance(nodes.size());
    std::size_t previous_count = input.ps.size() + 1;
    for (std::size_t turn = 0; turn < MAX_T; ++turn) {
        const auto visited =
            static_cast<std::size_t>(std::count(sim.visited.begin(), sim.visited.end(), true));
        if (visited == input.ps.size())
            break;
        if (visited != previous_count) {
            previous_count = visited;
            std::fill(distance.begin(), distance.end(), 1e100);
            using QueueItem = std::pair<double, std::size_t>;
            std::priority_queue<QueueItem, std::vector<QueueItem>, std::greater<QueueItem>> queue;
            for (std::size_t i = 0; i < input.ps.size(); ++i)
                if (!sim.visited[i]) {
                    distance[i] = 0;
                    queue.emplace(0, i);
                }
            while (!queue.empty()) {
                const auto [cost, v] = queue.top();
                queue.pop();
                if (cost != distance[v])
                    continue;
                for (const auto &[w, weight] : graph[v])
                    if (distance[w] > cost + weight) {
                        distance[w] = cost + weight;
                        queue.emplace(distance[w], w);
                    }
            }
        }
        P aim;
        double best = 1e100;
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            const auto cost = length(nodes[i] - sim.p) + distance[i];
            if (cost < best && free_segment(sim.p, nodes[i])) {
                best = cost;
                aim = nodes[i];
            }
        }
        if (best >= 1e99)
            throw std::runtime_error("no visible route to a remaining target");
        const P delta = aim - sim.p;
        const double distance_to_aim = length(delta);
        const double speed = std::min(1200.0, 0.35 * distance_to_aim);
        const P desired = delta * (speed / std::max(1.0, distance_to_aim));
        std::int64_t ax = 0, ay = 0;
        double merit = 1e100;
        const auto consider = [&](double x, double y) {
            const double norm = std::hypot(x, y);
            if (norm > 499) {
                x *= 499 / norm;
                y *= 499 / norm;
            }
            const auto ix = static_cast<std::int64_t>(std::llround(x)),
                       iy = static_cast<std::int64_t>(std::llround(y));
            const P velocity = sim.v + P(static_cast<double>(ix), static_cast<double>(iy)),
                    next = sim.p + velocity;
            const double cost = (velocity - desired).abs2() + 0.015 * (next - aim).abs2() +
                                (free_segment(sim.p, next) ? 0 : 1e12);
            if (cost < merit) {
                merit = cost;
                ax = ix;
                ay = iy;
            }
        };
        consider(desired.x - sim.v.x, desired.y - sim.v.y);
        consider(-sim.v.x, -sim.v.y);
        consider(0, 0);
        for (int i = 0; i < 16; ++i)
            for (double force : {250.0, 499.0}) {
                const double angle = static_cast<double>(i) * std::numbers::pi_v<double> / 8;
                consider(force * std::cos(angle), force * std::sin(angle));
            }
        out << "A " << ax << ' ' << ay << '\n';
        sim.query(input, 'A', ax, ay);
    }
    if (std::any_of(sim.visited.begin(), sim.visited.end(), [](bool v) { return !v; }))
        throw std::runtime_error("drone did not reach all targets in 5000 turns");
}
int main(int argc, char **argv) {
    return samples::main(
        argc, argv,
        [](auto seed, auto variant, auto &out) {
            if (variant.size() != 1)
                throw std::invalid_argument("variant must be A/B/C");
            out << std::setprecision(17) << gen(seed, variant[0]);
        },
        [](const auto &text, auto, auto &out) { solve(parse_input(text), out); });
}
