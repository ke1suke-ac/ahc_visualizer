"""Compile and run CUSTOMIZE.md's actual C++ blocks, including their stated insertion context."""
import argparse
import concurrent.futures
import json
import os
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
MARKERS = {
    "A": "// A: scalar定義を追加する場所",
    "B": "// B: 全体設定用のProblem()を追加する場所",
    "C": "// C: ケースごとの準備を追加する場所",
    "D": "// D: このフレームに記録する内容を追加する場所",
    "E": "rec.finish(ahcvis::Evaluation::valid(score));",
}
CASES = {
    "minimal": [],
    "metadata": ["METADATA_D"],
    "sampling": ["SAMPLING_B"],
    "score_only": [],
    "metrics": ["METRICS_A", "METRICS_D"],
    "optional": ["OPTIONAL_A", "OPTIONAL_D"],
    "static_metrics": ["STATIC_METRICS_A", "STATIC_METRICS_D"],
    "list_metrics": ["LIST_METRICS_A", "LIST_METRICS_D"],
    "scores": ["SCORE_B", "SCORE_D", "SCORE_E"],
    "grid": ["GRID_D"],
    "numeric": ["NUMERIC_C", "NUMERIC_D"],
    "composite": ["COMPOSITE_C", "COMPOSITE_D"],
    "composite_color": ["COMPOSITE_C", "COMPOSITE_COLOR_C", "COMPOSITE_D"],
    "tuple": ["TUPLE_C", "TUPLE_D"],
    "pair": ["TUPLE_C", "TUPLE_D"],
    "owned": ["OWNED_C", "OWNED_D"],
    "named": ["NAMED_C", "NAMED_D"],
    "static": ["STATIC_C", "STATIC_D"],
    "multi": ["MULTI_C", "MULTI_D"],
    "row": ["ROW_C", "ROW_D"],
    "flat": ["FLAT_C", "FLAT_D"],
    "compact": ["COMPACT_D"],
    "compact_static": ["COMPACT_STATIC_C"],
    "grid_options": ["GRID_OPTIONS_B", "DECIMAL_D"],
    "individual": ["GRID_OPTIONS_B", "INDIVIDUAL_C", "NAMED_D"],
    "formatter": ["FORMATTER_B", "DECIMAL_D"],
    "char32": ["CHAR32_B", "CHAR32_D"],
    "japanese": ["JAPANESE_D"],
    "ambiguous": ["AMBIGUOUS_B", "CHAR32_D"],
    "palette": ["PALETTE_B", "GRID_D"],
    "heatmap": ["HEATMAP_B", "DECIMAL_D"],
    "heatmap_auto": ["HEATMAP_B", "DECIMAL_D"],
    "heatmap_minimum": ["HEATMAP_B", "DECIMAL_D"],
    "marker": ["MARKER_D"],
    "path": ["PATH_C", "PATH_D"],
    "walls": ["WALLS_C", "WALLS_D"],
    "dynamic_walls": ["WALLS_C", "WALLS_D", "DYNAMIC_WALLS_D"],
    "invalid": ["INVALID_E"],
    "unknown": ["UNKNOWN_E"],
    "reject": ["REJECT_D"],
    "frame_number": ["FRAME_NUMBER_D"],
    "window": ["WINDOW_F"],
    "cancel": ["CANCEL_A", "CANCEL_D"],
    "observer": [],
    "masters": [],
    "app_config": ["APP_B"],
}
PROBES = {
    "japanese": 'assert(ahcvis::detail::grid_text(*last.grids[0],data.grids[0],1,1)=="壁"); assert(ahcvis::detail::grid_text(*last.grids[0],data.grids[0],0,0)=="道"); assert(last.markers[0].text=="人"); assert(last.action=="移動 6 手目");',
    "static_metrics": 'assert(p.config.static_metrics.size()==2); assert(ahcvis::detail::number(data.static_scalars[0])==3); assert(ahcvis::detail::number(data.static_scalars[1])==4); assert(data.frames[0].scalars.size()==1);',
    "list_metrics": 'assert(p.config.static_metrics[0].show_in_list && !p.config.static_metrics[1].show_in_list); assert(p.config.metrics[1].show_in_list && !p.config.metrics[2].show_in_list); assert(ahcvis::detail::number(data.static_scalars[1])==4); ahcvis::detail::Application app(p.config,cases); app.key(9); const auto screen=app.render(140,30).plain(); assert(screen.find("row")==std::string::npos); assert(screen.find("col")!=std::string::npos);',

    "score_only": "assert(p.config.metrics.empty());",
    "metrics": 'assert(p.config.metrics.size()==5 && p.config.metrics.back().label=="v5"); assert(ahcvis::detail::number(last.scalars[1])==2); assert(ahcvis::detail::format(last.scalars[2],p.config.metrics[2].format)=="2.00"); assert(ahcvis::detail::format(last.scalars[3],p.config.metrics[3].format)=="2.0000e+00"); assert(!std::get<bool>(data.frames.front().scalars[4]) && std::get<bool>(last.scalars[4]));',
    "optional": 'assert(data.frames.front().scalars[1].index()==0); assert(ahcvis::detail::format(last.scalars[1],p.config.metrics[1].format)=="0.3333"); assert(ahcvis::detail::number(data.frames[2].scalars[1])==1); assert(std::get<std::uint64_t>(last.scalars[2])==std::numeric_limits<std::uint64_t>::max());',
    "scores": 'assert(ahcvis::detail::format(data.evaluation.score,p.config.score_options.format)=="6.00"); assert(ahcvis::detail::format(last.score)=="6.000"); assert(!p.config.score_options.larger_is_better);',
    "grid": 'assert(data.grids.size()==1 && data.grids[0].name=="grid" && last.grids[0]->characters());',
    "numeric": '''
        assert(last.grids[0]->height == 3 && last.grids[0]->width == 4);
        const std::array<std::array<int, 4>, 3> expected{{{1, 1, 1, 0}, {0, 0, 1, 0}, {1, 1, 1, 0}}};
        for (std::size_t r = 0; r < 3; ++r)
            for (std::size_t c = 0; c < 4; ++c) {
                assert(ahcvis::detail::number(last.grids[0]->at(r, c)) == expected[r][c]);
                assert(ahcvis::detail::number(data.frames.front().grids[0]->at(r, c)) ==
                       (r == 0 && c == 0 ? 1 : 0));
            }
        // A separate case revisits cells; the same Problem must start fresh.
        ahcvis::detail::CaseData revisited;
        ahcvis::detail::Budget budget{0, 1024 * 1024};
        ahcvis::Recorder recorder(p.config, revisited, budget);
        std::istringstream input("2 2\\n..\\n..\\n"), output("R L R L");
        p(input, output, recorder);
        assert(revisited.complete && revisited.frames.size() == 5);
        const auto& initial = *revisited.frames.front().grids[0];
        const auto& second = *revisited.frames[1].grids[0];
        const auto& final = *revisited.frames.back().grids[0];
        assert(initial.height == 2 && initial.width == 2);
        assert(ahcvis::detail::number(initial.at(0, 0)) == 1);
        assert(ahcvis::detail::number(initial.at(0, 1)) == 0);
        assert(ahcvis::detail::number(second.at(0, 0)) == 1);
        assert(ahcvis::detail::number(second.at(0, 1)) == 1);
        assert(ahcvis::detail::number(final.at(0, 0)) == 3);
        assert(ahcvis::detail::number(final.at(0, 1)) == 2);
        assert(ahcvis::detail::number(final.at(1, 0)) == 0);
    ''',
    "named": 'assert(data.grids[0].name=="terrain");',
    "static": 'assert(data.grids[0].fixed && last.grids.empty() && last.markers.size()==1);',
    "multi": 'assert(data.grids.size()==2 && data.grids[0].fixed && !data.grids[1].fixed); assert(ahcvis::detail::number(last.grids[1]->at(2,0))==1); assert(ahcvis::detail::number(data.frames[0].grids[1]->at(2,0))==0);',
    "row": '''
        assert(last.grids[0]->height == 1 && last.grids[0]->width == 4);
        const std::array<int, 4> expected{2, 2, 3, 0};
        for (std::size_t c = 0; c < 4; ++c) {
            assert(ahcvis::detail::number(last.grids[0]->at(0, c)) == expected[c]);
            assert(ahcvis::detail::number(data.frames.front().grids[0]->at(0, c)) == (c == 0 ? 1 : 0));
        }
        ahcvis::detail::CaseData revisited;
        ahcvis::detail::Budget budget{0, 1024 * 1024};
        ahcvis::Recorder recorder(p.config, revisited, budget);
        std::istringstream input("2 2\\n..\\n..\\n"), output("R L R L");
        p(input, output, recorder);
        assert(revisited.complete && revisited.frames.size() == 5);
        const auto& initial = *revisited.frames.front().grids[0];
        const auto& final = *revisited.frames.back().grids[0];
        assert(initial.height == 1 && initial.width == 2);
        assert(ahcvis::detail::number(initial.at(0, 0)) == 1);
        assert(ahcvis::detail::number(initial.at(0, 1)) == 0);
        assert(ahcvis::detail::number(final.at(0, 0)) == 3);
        assert(ahcvis::detail::number(final.at(0, 1)) == 2);
    ''',
    "compact": 'assert(std::holds_alternative<std::vector<std::uint8_t>>(last.grids[0]->cells)); assert(ahcvis::detail::number(last.grids[0]->at(1,0))==100); assert(ahcvis::detail::number(last.grids[0]->at(1,2))==255);',
    "compact_static": 'assert(std::holds_alternative<std::vector<std::uint8_t>>(data.grids[0].fixed->cells)); assert(ahcvis::detail::number(data.grids[0].fixed->at(1,0))==100); assert(ahcvis::detail::number(data.grids[0].fixed->at(1,2))==255);',
    "grid_options": 'assert(data.grids[0].options.lines && !data.grids[0].options.coordinates && data.grids[0].display_width==6); for(const auto& f : data.frames) { assert(ahcvis::detail::number(f.grids[0]->at(1,0))==0.5); }',
    "individual": 'assert(data.grids[0].options.lines && !data.grids[0].options.coordinates && data.grids[0].display_width==8);',
    "formatter": 'assert(data.grids[0].options.cell_height==2); assert(data.grids[0].options.formatter(last.grids[0]->at(0,0),0,0)=="-1.5\\n0,0");',
    "char32": 'assert(ahcvis::detail::grid_text(*last.grids[0],data.grids[0],0,2)=="→");',
    "palette": 'assert(ahcvis::detail::cell_style(*last.grids[0],data.grids[0],1,1).background==4);',
    "heatmap": 'assert(data.grids[0].low==-3 && data.grids[0].high==3);',
    "heatmap_auto": 'assert(data.grids[0].low==-100 && data.grids[0].high==100);',
    "heatmap_minimum": 'assert(data.grids[0].low==-1.5 && data.grids[0].high==100);',
    "marker": 'assert(last.markers.size()==1 && last.markers[0].row==2 && last.markers[0].col==0);',
    "path": '''
        const auto check_position = [](const ahcvis::detail::CaseData& recorded) {
            for (const auto& f : recorded.frames) {
                assert(!f.markers.empty() && f.markers.size() <= 20);
                const auto& current = f.markers.front();
                assert(current.text == "P");
                for (std::size_t i = 1; i < f.markers.size(); ++i)
                    assert(f.markers[i].row != current.row || f.markers[i].col != current.col);
            }
        };
        check_position(data);
        assert(data.frames.front().markers.size() == 1 && last.markers.size() == 7);
        ahcvis::detail::CaseData revisited;
        ahcvis::detail::Budget budget{0, 1024 * 1024};
        ahcvis::Recorder recorder(p.config, revisited, budget);
        std::string moves;
        for (int i = 0; i < 12; ++i) moves += "R L ";
        std::istringstream input("2 2\\n..\\n..\\n"), output(moves);
        p(input, output, recorder);
        assert(revisited.complete && revisited.frames.size() == 25);
        check_position(revisited);
        const auto& final = revisited.frames.back();
        assert(final.markers.size() == 11);
        assert(final.markers.front().row == 0 && final.markers.front().col == 0);
        for (std::size_t i = 1; i < final.markers.size(); ++i)
            assert(final.markers[i].row == 0 && final.markers[i].col == 1);
    ''',
    "walls": '''
        assert(data.grids[0].walls && last.walls.empty());
        const auto& walls = *data.grids[0].walls;
        assert(walls.outer && walls.down.size() == 8 && walls.right.size() == 9);
        for (std::size_t i = 0; i < walls.down.size(); ++i)
            assert(static_cast<bool>(walls.down[i]) == (i == 1 || i == 5));
        for (std::size_t i = 0; i < walls.right.size(); ++i)
            assert(static_cast<bool>(walls.right[i]) == (i == 3 || i == 4));
    ''',
    "dynamic_walls": 'assert(data.frames[1].walls[0]->right[0] && !data.frames[2].walls[0]->right[0]); for(const auto& f : data.frames) { assert(f.walls[0]->down[1] && f.walls[0]->down[5]); assert(f.walls[0]->right[3] && f.walls[0]->right[4]); }',
    "frame_number": 'assert(last.action=="Observation 6: simulator step 6");',
    "window": 'assert(data.timeline==ahcvis::TimelineKind::Windowed); ahcvis::detail::Application app(p.config,cases); assert(app.view().frame==0); assert(ahcvis::detail::number(data.evaluation.score)==6);',
    "cancel": 'assert(p.config.static_metrics.size()==1 && p.config.static_metrics[0].label=="open_cells"); assert(ahcvis::detail::number(data.static_scalars[0])==11); for(const auto& f : data.frames) { assert(f.scalars.size()==1); }',
    "masters": 'assert(ahcvis::detail::number(last.scalars[1])==0);',
    "app_config": 'assert(p.config.page_step==20 && p.config.fps==5 && p.config.width==100 && p.config.height==30 && p.config.memory_mib==512);',
}

# Both layouts must show the same per-cell counts, including revisits and case resets.
PROBES["flat"] = PROBES["numeric"]
PROBES["composite"] = '''
    const auto& def = data.grids[0];
    assert(last.grids[0]->composite && last.grids[0]->height == 3 && last.grids[0]->width == 4);
    assert(ahcvis::detail::grid_text(*data.frames[0].grids[0], def, 0, 0) == ".\\nn=1");
    assert(ahcvis::detail::grid_text(*data.frames[0].grids[0], def, 2, 0) == ".\\nn=0");
    assert(ahcvis::detail::grid_text(*last.grids[0], def, 2, 0) == ".\\nn=1");
    assert(ahcvis::detail::grid_text(*last.grids[0], def, 1, 1) == "#\\nn=0");
    assert(ahcvis::detail::cell_changed(*last.grids[0], *data.frames[0].grids[0], def, 2, 0));
'''
PROBES["composite_color"] = PROBES["composite"] + '''
    assert(def.low == 0 && def.high == 1);
    assert(ahcvis::detail::cell_style(*last.grids[0], def, 2, 0).background == 1);
    assert(ahcvis::detail::cell_style(*last.grids[0], def, 0, 3).background == 4);
'''
PROBES["tuple"] = PROBES["pair"] = PROBES["composite"]
PROBES["owned"] = '''
    assert(ahcvis::detail::grid_text(*data.frames[0].grids[0], data.grids[0], 0, 0) == "0");
    assert(ahcvis::detail::grid_text(*last.grids[0], data.grids[0], 2, 0) == "6");
    ahcvis::detail::CaseData revisited;
    ahcvis::detail::Budget budget{0, 1024 * 1024};
    ahcvis::Recorder recorder(p.config, revisited, budget);
    std::istringstream input("2 2\\n..\\n..\\n"), output("R L R L");
    p(input, output, recorder);
    assert(revisited.complete && revisited.frames.size() == 5);
    assert(ahcvis::detail::grid_text(*revisited.frames.front().grids[0], revisited.grids[0], 0, 0) == "0");
    assert(ahcvis::detail::grid_text(*revisited.frames.back().grids[0], revisited.grids[0], 0, 0) == "0,2,4");
'''


def compose(blocks, name, selected):
    source = blocks["MASTERS"] if name == "masters" else blocks["MINIMAL"]
    for scope, marker in MARKERS.items():
        parts = [blocks[key] for key in selected if key.endswith("_" + scope) and key != "COMPOSITE_COLOR_C"]
        if parts:
            assert source.count(marker) == 1, (name, marker)
            source = source.replace(marker, "\n".join(parts))
    if "COMPOSITE_COLOR_C" in selected:
        marker = 'const auto cells_id = rec.add_grid("cells", options);'
        assert source.count(marker) == 1
        source = source.replace(marker, blocks["COMPOSITE_COLOR_C"] + "\n" + marker)
    if name == "pair":
        source = source.replace('using Cell = std::tuple<char, int>;', 'using Cell = std::pair<char, int>;')
    if "WINDOW_F" in selected:
        start = source.index("    void operator()")
        end = source.index("\n};", start)
        source = source[:start] + blocks["WINDOW_F"] + source[end:]
    if name == "score_only":
        source = source.replace('    ahcvis::MetricId steps = config.metric("steps");\n', "")
        source = source.replace("                    frame.set(steps, state.steps);\n", "")
        # State remains an argument to the callback, but this example does not read it.
        source = source.replace("const practice::State& state", "const practice::State&")
    if name in ("heatmap_auto", "heatmap_minimum"):
        source = source.replace("    config.grid_defaults.range = std::pair{-3.0, 3.0};\n", "")
    if name == "heatmap_minimum":
        source = source.replace("    config.grid_defaults.zero_center = true;\n", "")
    if name == "observer":
        source = source.replace('"templates/lib.hpp"', '"teaching_lib.hpp"').replace("practice::", "teaching::")
    return source + "\n"


def probe(name, source):
    count = 3 if name == "sampling" else 3 if name == "reject" else 4 if name == "window" else 1042 if name == "masters" else 7
    validity = "Invalid" if name in ("invalid", "reject") else "Unknown" if name == "unknown" else "Valid"
    return f'''#define main documented_main
#include "{source.name}"
#undef main
#include <cassert>
int main(int argc, char** argv) {{
    assert(argc >= 3);
    Problem p;
    ahcvis::detail::Options options;
    options.input=std::filesystem::path(argv[1]);
    options.output=std::filesystem::path(argv[2]);
    auto cases=ahcvis::load_cases(p.config,options,std::ref(p));
    assert(cases.size()==1);
    const auto& data=cases.front();
    const auto& last=data.frames.back();
    static_cast<void>(last);
    assert(!data.failed && data.frames.size()=={count});
    assert(data.complete=={'false' if name=='reject' else 'true'});
    assert(data.evaluation.validity==ahcvis::Evaluation::Validity::{validity});
    {PROBES.get(name, '')}
    return documented_main(argc,argv);
}}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--build", type=Path, default=ROOT / "build/customize")
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--compile-only", action="store_true")
    parser.add_argument("--windows-target", action="store_true", help="link a MinGW-w64 cross build")
    parser.add_argument("--only", nargs="+", choices=sorted(CASES), help="check only these documented examples")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    args.build = args.build.resolve()
    args.build.mkdir(parents=True, exist_ok=True)
    document = (ROOT / "docs/CUSTOMIZE.md").read_text(encoding="utf-8")
    matches = re.findall(r"\*\*コード ([A-Z0-9_]+)（[^\n]+）\*\*\n\n```cpp\n(.*?)\n```", document, re.S)
    blocks = dict(matches)
    assert len(matches) == len(blocks) == document.count("```cpp"), "untracked/duplicate C++ block"
    used = {"MINIMAL", "OBSERVER_LIB", "MASTERS"} | {key for keys in CASES.values() for key in keys}
    assert used | {"LAZY_MINIMAL", "PADDING_MINIMAL", "COORDINATE_MINIMAL", "RAW_ARRAY_MINIMAL", "SUMMARY_MINIMAL", "SUMMARY_TYPED", "SUMMARY_PADDING", "SUMMARY_STATIC"} == set(blocks), ("uncovered blocks", set(blocks) - used)
    (args.build / "teaching_lib.hpp").write_text(blocks["OBSERVER_LIB"] + "\n", encoding="utf-8")
    (args.build / "in.txt").write_text("3 4\n....\n.#..\n....\n", encoding="utf-8")
    (args.build / "out.txt").write_text("R\nR\nD\nD\nL\nL\n", encoding="utf-8")
    windows = os.name == "nt" or args.windows_target
    flags = ["-std=c++20", "-O0", "-Wall", "-Wextra", "-Wshadow", "-Wconversion", "-Wno-expansion-to-defined", "-Werror"]

    def check(name):
        source = args.build / (name + ".cpp")
        source.write_text(compose(blocks, name, CASES[name]), encoding="utf-8")
        checked = args.build / (name + "_checked.cpp")
        checked.write_text(probe(name, source), encoding="utf-8")
        binary = args.build / (name + (".exe" if windows else ""))
        command = [args.compiler, *flags, "-I", str(ROOT), str(checked), "-o", str(binary)]
        if windows:
            command.append("-lshell32")
        compilation = subprocess.run(command, capture_output=True, text=True)
        if compilation.returncode:
            raise RuntimeError(name + " compile:\n" + compilation.stderr)
        if not args.compile_only:
            data = ROOT / "examples/masters2025_qual/data" if name == "masters" else args.build
            inp = data / "in/0000.txt" if name == "masters" else data / "in.txt"
            out = data / "out/0000.txt" if name == "masters" else data / "out.txt"
            run = subprocess.run([str(binary), str(inp), str(out), "--dump", "--width", "140", "--height", "40"],
                                 capture_output=True, text=True, encoding="utf-8", timeout=30)
            expected = 1 if name in ("invalid", "reject") else 0
            if run.returncode != expected or "CASE\t" not in run.stdout:
                raise RuntimeError(name + " runtime:\n" + run.stdout + run.stderr)
            (args.build / (name + ".log")).write_text(run.stdout + run.stderr, encoding="utf-8")
            if name == "formatter":
                assert "-1.5" in run.stdout and "0,0" in run.stdout
            if name == "scores":
                assert "Final score: 6.00" in run.stdout and "provisional=6.00 " in run.stdout
        return name

    selected = args.only or list(CASES)
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for name in pool.map(check, selected):
            print("PASS " + name, flush=True)
    result = {"cpp_blocks": len(blocks), "programs": len(selected), "selected_programs": selected, "compiler": args.compiler,
              "flags": flags, "executed": not args.compile_only, "status": "passed"}
    (args.build / "result.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(result), flush=True)


if __name__ == "__main__":
    main()
