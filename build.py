"""Optional convenience builder; running a viewer itself needs only C++20."""
import argparse
import concurrent.futures
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
FLAGS = ["-std=c++20", "-O2", "-Wall", "-Wextra", "-Wshadow", "-Wconversion",
         "-Wno-expansion-to-defined", "-Werror"]

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--output", type=Path, default=ROOT / "build/local")
    parser.add_argument("--tests", action="store_true")
    parser.add_argument("--samples", action="store_true", help="also build data generators/greedy solvers")
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("targets", nargs="*")
    args = parser.parse_args()
    sources = {p.parent.name: p for p in sorted((ROOT / "examples").glob("*/problem.cpp"))}
    sources.update({"template_grid": ROOT / "templates/grid.cpp",
                    "template_scalars": ROOT / "templates/scalars.cpp"})
    if args.tests:
        sources.update({"core": ROOT / "tests/core.cpp", "ahc_reference": ROOT / "tests/ahc_reference.cpp",
                        "composite": ROOT / "tests/composite.cpp", "review": ROOT / "tests/review.cpp", "japanese_test": ROOT / "tests/japanese.cpp", "workbench_test": ROOT / "tests/workbench.cpp", "review_v9": ROOT / "tests/review_v9.cpp", "review_v10": ROOT / "tests/review_v10.cpp", "summaries": ROOT / "tests/summaries.cpp", "review_v12": ROOT / "tests/review_v12.cpp", "tour_test": ROOT / "tests/tour.cpp"})
    if args.samples:
        for filename in ["generate.cpp", "solve.cpp"]:
            sources.update({p.parent.name + "_sample": p for p in sorted((ROOT / "examples").glob("*/" + filename))})
    names = args.targets or list(sources)
    if any(name not in sources for name in names) or args.jobs < 1:
        parser.error("unknown target or invalid --jobs; targets: " + ", ".join(sources))
    args.output.mkdir(parents=True, exist_ok=True)
    def compile_one(name):
        binary = args.output / (name + (".exe" if os.name == "nt" else ""))
        command = [args.compiler, *FLAGS, str(sources[name]), "-o", str(binary)]
        if os.name == "nt":
            command.append("-lshell32")
        result = subprocess.run(command, text=True, encoding="utf-8", errors="replace", stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        return name, result
    success = True
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for name, result in pool.map(compile_one, names):
            print(("OK " if result.returncode == 0 else "FAIL ") + name, flush=True)
            if result.stdout:
                print(result.stdout, end="")
            success &= result.returncode == 0
    return 0 if success else 1

if __name__ == "__main__":
    sys.exit(main())
