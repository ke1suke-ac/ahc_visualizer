#include "../../ahc_visualizer.hpp"

// Artificial cases for UI/state/error inspection, deliberately separate from contest data.
struct Problem {
    ahcvis::AppConfig config;
    ahcvis::StaticMetricId input_seed = config.static_metric("seed");
    ahcvis::MetricId amount = config.metric("amount"), step = config.metric("step", {}, false),
                     ratio = config.metric("ratio");
    void operator()(std::istream &in, std::istream &out, ahcvis::Recorder &rec) const {
        std::string mode;
        int seed = 0;
        if (!(in >> mode >> seed))
            rec.reject("bad gallery input");
        rec.set_static(input_seed, seed);
        const bool grid = mode != "scalar", fixed = mode == "static";
        if (mode == "window")
            rec.timeline(ahcvis::TimelineKind::Windowed);
        ahcvis::GridId id{0};
        if (grid)
            id = rec.add_grid(mode == "other" ? "other-grid" : "board");
        std::vector<std::string> board(6, std::string(10, '.'));
        if (fixed)
            rec.set_static_grid(id, board);
        int value = 0;
        std::size_t t = 0;
        do {
            if (mode == "partial" && t == 12)
                rec.reject("intentional invalid operation at step 12");
            auto frame = rec.frame();
            if (mode == "error" && t == 8)
                board.pop_back(); // intentional shape mismatch, not an invalid answer
            if (grid) {
                if (!fixed)
                    frame.grid(id, board);
                frame.marker(id, (t / 10) % 6, t % 10, "P");
            }
            frame.set(amount, value + seed * 100);
            frame.set(step, t);
            frame.set(ratio, static_cast<double>(value) / 13.0);
            frame.score(value + seed * 100);
            frame.action("Feature case: " + mode + " (intentional states; not an AtCoder problem)");
            rec.push(std::move(frame));
            ++t;
            if (fixed)
                break;
        } while (out >> value);
        if (mode == "unknown")
            rec.finish(ahcvis::Evaluation::unknown());
        else if (mode == "invalid")
            rec.finish(
                ahcvis::Evaluation::invalid("intentional final-condition failure", ahcvis::value_of(0)));
        else
            rec.finish(ahcvis::Evaluation::valid(value + seed * 100));
    }
};
#ifndef AHC_VIS_TEST
int main(int argc, char **argv) {
    Problem p;
    return ahcvis::run(argc, argv, p.config, std::ref(p));
}
#endif
