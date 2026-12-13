#include "../../ahc_visualizer.hpp"
#include <numeric>

// 8台への貪欲ジョブ割当。後半のfmt_*は数値表示の境界を確認する専用項目。
struct Problem {
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId jobs = config.static_metric("jobs"), machines = config.static_metric("machines");
    // 入力由来の分析値。詳細には出すが、一覧には不要なので第3引数をfalseにする。
    ahcvis::StaticMetricId shortest = config.static_metric("min_job", {}, false),
                           longest = config.static_metric("max_job", {}, false),
                           sum_jobs = config.static_metric("sum_jobs", {}, false),
                           lower_bound = config.static_metric("lowerbound", {}, false),
                           mean = config.static_metric("mean_job", ahcvis::MetricFormat::fixed(2), false);
    std::array<ahcvis::MetricId, 8> loads, counts, busy, utilization;
    ahcvis::MetricId completed = config.metric("completed"), total = config.metric("total");
    ahcvis::MetricId largest = config.metric("int64_max", {}, false),
                     smallest = config.metric("int64_min", {}, false),
                     unsigned_max = config.metric("uint64_max", {}, false);
    ahcvis::MetricId undefined = config.metric("undefined", {}, false),
                     nan = config.metric("fmt_NaN", {}, false),
                     positive_inf = config.metric("fmt_+Inf", {}, false),
                     negative_inf = config.metric("fmt_-Inf", {}, false);
    ahcvis::MetricId tiny = config.metric("scientific", ahcvis::MetricFormat::scientific(5), false),
                     automatic = config.metric({}, {}, false);
    Problem() {
        config.score_options.larger_is_better = false;
        config.page_step = 7;
        for (std::size_t i = 0; i < 8; ++i) {
            loads[i] = config.metric("worker_" + std::to_string(i) + "_long_load_label");
            counts[i] = config.metric("jobs" + std::to_string(i), {}, false);
            busy[i] = config.metric("busy" + std::to_string(i), {}, false);
            utilization[i] = config.metric("util" + std::to_string(i), ahcvis::MetricFormat::fixed(4), false);
        }
    }
    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        std::size_t n = 0;
        if (!(in >> n) || n > 10000)
            rec.reject("bad job count");
        std::vector<int> duration(n);
        for (auto &d : duration)
            if (!(in >> d) || d <= 0)
                rec.reject("bad duration");
        rec.set_static(jobs, n);
        rec.set_static(machines, 8);
        const auto total_duration = std::accumulate(duration.begin(), duration.end(), std::int64_t{0});
        rec.set_static(sum_jobs, total_duration);
        if (!duration.empty()) {
            const auto [low, high] = std::minmax_element(duration.begin(), duration.end());
            rec.set_static(shortest, *low);
            rec.set_static(longest, *high);
            rec.set_static(mean, static_cast<double>(total_duration) / static_cast<double>(n));
            rec.set_static(lower_bound, std::max<std::int64_t>(*high, (total_duration + 7) / 8));
        }
        std::array<std::int64_t, 8> work{}, number{};
        std::int64_t sum = 0;
        const auto record = [&](std::size_t t, std::string action) {
            auto frame = rec.frame();
            frame.info({static_cast<std::int64_t>(t), "", "", false});
            frame.action(std::move(action));
            frame.set(completed, t);
            frame.set(total, sum);
            const auto makespan = *std::max_element(work.begin(), work.end());
            frame.score(makespan);
            for (std::size_t i = 0; i < 8; ++i) {
                frame.set(loads[i], work[i]);
                frame.set(counts[i], number[i]);
                frame.set(busy[i], work[i] > 0);
                if (makespan)
                    frame.set(utilization[i], static_cast<double>(work[i]) / static_cast<double>(makespan));
            }
            frame.set(largest, std::numeric_limits<std::int64_t>::max());
            frame.set(smallest, std::numeric_limits<std::int64_t>::min());
            frame.set(unsigned_max, std::numeric_limits<std::uint64_t>::max());
            frame.set(nan, std::numeric_limits<double>::quiet_NaN());
            frame.set(positive_inf, std::numeric_limits<double>::infinity());
            frame.set(negative_inf, -std::numeric_limits<double>::infinity());
            frame.set(tiny, 1e-12 * static_cast<double>(t + 1));
            frame.set(automatic, t % 2 == 0); // default label; undefined is intentionally not set
            rec.push(std::move(frame));
        };
        record(0, "Initial state; fmt_* values are formatting checks, not simulation statistics");
        for (std::size_t t = 0; t < n; ++t) {
            std::size_t machine = 0;
            if (!(out >> machine) || machine >= 8)
                rec.reject("missing/invalid machine");
            work[machine] += duration[t];
            ++number[machine];
            sum += duration[t];
            record(t + 1, "Job " + std::to_string(t) + " duration=" + std::to_string(duration[t]) +
                              " -> worker " + std::to_string(machine));
        }
        std::string extra;
        if (out >> extra)
            rec.reject("extra assignment");
        rec.finish(ahcvis::Evaluation::valid(*std::max_element(work.begin(), work.end())));
    }
};
#ifndef AHC_VIS_TEST
int main(int argc, char **argv) {
    Problem p;
    return ahcvis::run(argc, argv, p.config, std::ref(p));
}
#endif
