"""Build and run portable tests. Add --pty for Linux interactive terminal tests."""
import argparse
import importlib.util
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--compiler", default="g++")
parser.add_argument("--build", type=Path, default=ROOT / "build/local")
parser.add_argument("--no-build", action="store_true")
parser.add_argument("--pty", action="store_true")
args = parser.parse_args()
if args.pty and (os.name != 'posix' or importlib.util.find_spec('pyte') is None):
    parser.error('--pty requires Linux and pyte: python3 -m pip install pyte')
args.build = args.build.resolve()
subprocess.run([sys.executable, str(ROOT / "tests/check_docs.py")], check=True)
if not args.no_build:
    subprocess.run([sys.executable, str(ROOT / "build.py"), "--compiler", args.compiler,
                    "--output", str(args.build), "--tests"], check=True)
def binary(name):
    return str(args.build / (name + (".exe" if os.name == "nt" else "")))
for name in ["core", "ahc_reference", "composite", "review", "japanese_test", "workbench_test", "review_v9", "review_v10", "summaries", "review_v12", "tour_test"]:
    subprocess.run([binary(name)], check=True)
subprocess.run([sys.executable, str(ROOT / "tests/check_score_differences.py"), "--compiler", args.compiler, "--build", str(args.build / "differences")], check=True)
if os.name == "posix":
    subprocess.run([sys.executable, str(ROOT / "tests/headless_interrupt.py"), binary("review")], check=True)
for folder in sorted((ROOT / "examples").iterdir()):
    if not (folder / "problem.cpp").exists():
        continue
    result = subprocess.run([binary(folder.name), str(folder / "data/in"), str(folder / "data/out"), "--dump"],
                            text=True,encoding="utf-8", capture_output=True)
    if result.returncode != (1 if folder.name == "case_gallery" else 0) or "CASE\t" not in result.stdout:
        raise RuntimeError(folder.name + "\n" + result.stderr)
for name in ["template_grid", "template_scalars"]:
    subprocess.run([binary(name), str(ROOT / "templates/data/in"), str(ROOT / "templates/data/out"), "--dump"],
                   stdout=subprocess.DEVNULL, check=True)
subprocess.run([sys.executable, str(ROOT / "tests/compare_masters.py"), str(args.build), args.compiler], check=True)
subprocess.run([sys.executable, str(ROOT / "tests/run_state_checks.py"), args.compiler], check=True)
subprocess.run([sys.executable, str(ROOT / "tests/check_samples.py"), "--build", str(args.build), "--compiler", args.compiler], check=True)
subprocess.run([sys.executable, str(ROOT / "tests/check_ab_samples.py"), binary("ahc026")], check=True)
subprocess.run([sys.executable, str(ROOT / "tests/check_tour.py"), str(args.build)], check=True)
subprocess.run([sys.executable, str(ROOT / "tests/check_sampling.py"), "--compiler", args.compiler,
                "--build", str(args.build / "sampling")], check=True)
if args.pty:
    if os.name != "posix":
        parser.error("--pty requires Linux; use the manual terminal checklist on Windows")
    subprocess.run([sys.executable, str(ROOT / "tests/pty_test.py"), binary("masters2025_final")], check=True)
    subprocess.run([sys.executable, str(ROOT / "tests/feature_pty.py"), str(args.build)], check=True)
    subprocess.run([sys.executable, str(ROOT / "tests/japanese_pty.py"), str(args.build)], check=True)
    subprocess.run([sys.executable, str(ROOT / "tests/workbench_pty.py"), str(args.build)], check=True)
    subprocess.run([sys.executable, str(ROOT / "tests/summary_pty.py"), str(args.build)], check=True)
    subprocess.run([sys.executable, str(ROOT / "tests/tour_pty.py"), str(args.build)], check=True)
print("All requested tests passed.")
