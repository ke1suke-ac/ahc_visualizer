"""Rebuild realistic contest data and feature demos. --official-inputs also regenerates AHC inputs with Rust."""
import argparse
from collections import deque
import hashlib
import json
import os
from pathlib import Path
import random
import subprocess
import sys
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parents[1]
MASTERS = {
    "masters2024_qual": [(0, "A"), (7, "A"), (13, "A")],
    "masters2024_final": [(0, "A"), (1, "B"), (2, "C")],
    "masters2025_qual": [(0, "A"), (1, "B"), (2, "C")],
    "masters2025_final": [(0, "A"), (1, "B"), (2, "C")],
    "masters2026_qual": [(0, "A"), (1, "B"), (2, "C")],
    "masters2026_final": [(0, "A"), (1, "A"), (2, "A")],
}
OFFICIAL = {
    "ahc034": ("https://img.atcoder.jp/ahc034/vImT4eac.zip", "760ada866c10f11d9f914a5934139cfe740556a07f60e2b6c9b4d17148c6c7fe"),
    "ahc050": ("https://img.atcoder.jp/ahc050/k1BmZE1o.zip", "86f8e49153c72e20637cc166419e3eae929324ffb515c3a0c8bd25e219a11692"),
}
ALGORITHMS = {
    "masters2024_qual": "sampled improving swaps / shortest-path routing",
    "masters2024_final": "offline true-state nearest-target / visibility graph / feedback control",
    "masters2025_qual": "reachable-ore greedy / obstacle removal / carry and roll",
    "masters2025_final": "nearest-neighbour routing with coincident hands",
    "masters2026_qual": "greedy corridor set cover / 2-state bouncing robots",
    "masters2026_final": "profitable repeated line stamps / rotation / residual painting",
    "ahc034": "nearby supply-demand transport greedy",
    "ahc050": "minimum next-step probability greedy",
}
CHECKER = r'''use std::{env,fs};
fn main() {
 let a:Vec<String>=env::args().collect();
 let input=tools::parse_input(&fs::read_to_string(&a[1]).unwrap());
 match tools::parse_output(&input,&fs::read_to_string(&a[2]).unwrap()) {
  Ok(output)=>{let (score,error)=tools::compute_score(&input,&output);println!("{}\t{}",score,error);if !error.is_empty(){std::process::exit(1);}},
  Err(error)=>{eprintln!("{}",error);std::process::exit(2);}
 }
}
'''

def digest(data):
    return hashlib.sha256(data).hexdigest()

def put_pair(folder, filename, inp, answer):
    for kind, text in [("in", inp), ("out", answer)]:
        p = folder / kind / filename
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(text if isinstance(text, bytes) else text.encode("utf-8"))

def official_tools(name, cache):
    folder = cache / name
    project = folder / "tools"
    if not (project / "Cargo.toml").exists():
        url, expected = OFFICIAL[name]
        archive = cache / (name + ".zip")
        cache.mkdir(parents=True, exist_ok=True)
        data = urllib.request.urlopen(url, timeout=60).read()
        if digest(data) != expected:
            raise RuntimeError("official archive changed: " + name)
        archive.write_bytes(data)
        with zipfile.ZipFile(archive) as z:
            for entry in z.namelist():
                if not (folder / entry).resolve().is_relative_to(folder.resolve()):
                    raise RuntimeError("unsafe archive entry")
            z.extractall(folder)
    (project / "src/bin/ahcvis_check.rs").write_text(CHECKER, encoding="utf-8")
    subprocess.run(["cargo", "build", "--locked", "--release", "--no-default-features", "--bin", "gen", "--bin", "ahcvis_check"], cwd=project, check=True)
    return project / "target/release"

def walk_cases():
    for seed, (height, width) in enumerate([(12, 22), (18, 32), (24, 48)]):
        rng = random.Random(seed + 20261110)
        board = [["#" if rng.random() < .18 else "." for _ in range(width)] for _ in range(height)]
        for c in range(width):
            board[0][c] = "."
        for r in range(height):
            board[r][0] = "."
        def neighbours(p):
            r, c = p
            for dr, dc, action in [(-1, 0, "U"), (1, 0, "D"), (0, -1, "L"), (0, 1, "R")]:
                nr, nc = r + dr, c + dc
                if 0 <= nr < height and 0 <= nc < width and board[nr][nc] == ".":
                    yield (nr, nc), action
        reachable = {(0, 0)}
        q = deque(reachable)
        while q:
            for v, _ in neighbours(q.popleft()):
                if v not in reachable:
                    reachable.add(v); q.append(v)
        if len(reachable) < height * width * .7:
            raise RuntimeError("walking sample has too small a reachable area")
        for r in range(height):
            for c in range(width):
                if (r, c) not in reachable:
                    board[r][c] = "#"
        visited, position, actions = {(0, 0)}, (0, 0), []
        while len(visited) < len(reachable):
            parent = {position: None}; q = deque([position]); target = None
            while q:
                v = q.popleft()
                if v not in visited:
                    target = v; break
                for w, action in neighbours(v):
                    if w not in parent:
                        parent[w] = (v, action); q.append(w)
            path = []
            while target != position:
                before, action = parent[target]; path.append((target, action)); target = before
            for position, action in reversed(path):
                actions.append(action); visited.add(position)
        inp = f"{height} {width}\n" + "\n".join("".join(row) for row in board) + "\n"
        answer = "\n".join(actions) + "\n"
        for folder in [ROOT / "templates/data", ROOT / "examples/grid_features/data", ROOT / "examples/composite_cells/data", ROOT / "examples/grid_summaries/data"]:
            put_pair(folder, f"{seed:04}.txt", inp, answer)
        label = ["小さい盤面", "中くらいの盤面", "大きい盤面"][seed]
        put_pair(ROOT / "examples/japanese/data", f"{seed:04}_{label}.txt", inp, answer)

def feature_cases():
    walk_cases()
    for seed in range(3):
        rng = random.Random(400 + seed)
        jobs = [rng.randint(1, 1000) for _ in range(80 + seed * 64)]
        loads, answer = [0] * 8, []
        for duration in jobs:
            machine = min(range(8), key=lambda i: (loads[i], i))
            loads[machine] += duration; answer.append(machine)
        put_pair(ROOT / "examples/scalar_features/data", f"{seed:04}.txt",
                 str(len(jobs)) + "\n" + " ".join(map(str, jobs)) + "\n", "\n".join(map(str, answer)) + "\n")
    modes = ["grid", "scalar", "other", "window", "static", "partial", "invalid", "unknown", "error"]
    gallery = ROOT / "examples/case_gallery/data"
    for i in range(36):
        mode = modes[i % len(modes)]
        put_pair(gallery, f"{i:02}_{mode}.txt", f"{mode} {i}\n", "\n".join(str(t * (i + 1)) for t in range(1, 61)) + "\n")
    for i, name in enumerate(["1.txt", "10.txt", "2.txt", "日本語 空白.txt"]):
        put_pair(gallery, name, f"grid {40+i}\n", "\n".join(map(str, range(1, 61))) + "\n")
    (gallery / "in/input_only.txt").write_text("not a paired case\n")
    (gallery / "out/output_only.txt").write_text("not a paired case\n")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--build", type=Path, default=ROOT / "build/local")
    parser.add_argument("--no-build", action="store_true")
    parser.add_argument("--official-inputs", action="store_true", help="download/build official Rust tools; requires cargo")
    parser.add_argument("--official-tools", type=Path, default=ROOT / "build/official")
    args = parser.parse_args()
    args.build = args.build.resolve(); args.official_tools = args.official_tools.resolve()
    names = [*MASTERS, *OFFICIAL]
    if not args.no_build:
        subprocess.run([sys.executable, str(ROOT / "build.py"), "--compiler", args.compiler, "--output", str(args.build),
                        "--samples", *names, *(name + "_sample" for name in names)], check=True)
    suffix = ".exe" if os.name == "nt" else ""
    manifest_path = ROOT / "docs/sample_manifest.json"
    previous = {(r["problem"], r["file"]): r for r in json.loads(manifest_path.read_text(encoding="utf-8"))} if manifest_path.exists() else {}
    manifest = []
    for name in names:
        folder = ROOT / "examples" / name / "data"
        generator, checker = None, None
        if name in OFFICIAL and args.official_inputs:
            binaries = official_tools(name, args.official_tools)
            seed_file = args.official_tools / "seeds.txt"; seed_file.write_text("0\n1\n2\n")
            (folder / "in").mkdir(parents=True, exist_ok=True)
            subprocess.run([str(binaries / ("gen" + suffix)), str(seed_file), "-d", str(folder / "in")], check=True)
            checker = binaries / ("ahcvis_check" + suffix)
        for index, (seed, variant) in enumerate(MASTERS.get(name, [(0, ""), (1, ""), (2, "")])):
            filename = f"{index:04}.txt"
            sample = args.build / (name + "_sample" + suffix)
            if name in MASTERS:
                inp = subprocess.check_output([str(sample), "gen", str(seed), variant])
                command = [str(sample), "solve", str(seed)]
            else:
                inp = (folder / "in" / filename).read_bytes()
                command = [str(sample)]
            answer = subprocess.run(command, input=inp, stdout=subprocess.PIPE, check=True).stdout
            put_pair(folder, filename, inp, answer)
            view = subprocess.run([str(args.build / (name + suffix)), str(folder / "in" / filename), str(folder / "out" / filename), "--dump"],
                                  text=True, capture_output=True, check=True)
            fields = view.stdout.splitlines()[0].split("\t")
            if fields[2] != "VALID":
                raise RuntimeError("sample is not valid: " + view.stdout.splitlines()[0])
            record = dict(problem=name, file=filename, seed=seed, variant=variant, algorithm=ALGORITHMS[name],
                          generator="provided C++ lib.hpp::gen" if name in MASTERS else "official Rust generator",
                          input_sha256=digest(inp), output_sha256=digest(answer), output_lines=len(answer.splitlines()),
                          frames=int(fields[5]), score=int(fields[4]))
            if checker:
                result = subprocess.check_output([str(checker), str(folder / "in" / filename), str(folder / "out" / filename)], text=True)
                official_score = int(result.split("\t")[0])
                if official_score != record["score"]:
                    raise RuntimeError("official score mismatch: " + name)
                record["official_rust_score"] = official_score
            else:
                old = previous.get((name, filename), {})
                # Preserve a prior official check only for exactly the same input, answer and score.
                if all(old.get(k) == record[k] for k in ("input_sha256", "output_sha256", "score")) and "official_rust_score" in old:
                    record["official_rust_score"] = old["official_rust_score"]
            manifest.append(record)
            print(f"{name}/{filename}: {record['frames']} frames, score={record['score']}", flush=True)
    feature_cases()
    manifest_path.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print("Regenerated 24 contest cases, 3 walking cases, 3 scalar cases and 40 gallery cases.")

if __name__ == "__main__":
    main()
