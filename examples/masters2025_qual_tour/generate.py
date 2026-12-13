"""Regenerate the 12 official-style inputs and both independently scored greedy outputs."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='g++')
    args = parser.parse_args()
    build = ROOT / 'build/tour_generation'
    build.mkdir(parents=True, exist_ok=True)
    suffix = '.exe' if os.name == 'nt' else ''
    generator, checker = build / ('generate' + suffix), build / ('check' + suffix)
    flags = ['-std=c++20', '-O2', '-Wall', '-Wextra', '-Wshadow', '-Wconversion',
             '-Wno-expansion-to-defined', '-Werror']
    subprocess.run([args.compiler, *flags, str(HERE / 'generate.cpp'), '-o', str(generator)], check=True)
    subprocess.run([args.compiler, *flags, '-DUSE_ORIGINAL',
                    str(HERE.parent / 'masters2025_qual/baseline.cpp'), '-o', str(checker)], check=True)
    manifest = []
    cases = [(variant, seed) for variant, seeds in
             [('C', [0, 2, 4, 11]), ('B', [0, 1, 2, 33]), ('A', [0, 1, 2, 3])]
             for seed in seeds]
    for index, (variant, seed) in enumerate(cases):
        name = f'{index:02}_{variant}_seed{seed}.txt'
        if variant == 'C' and seed == 11:
            name = f'{index:02}_C_日本語 空白.txt'
        inp = subprocess.check_output([str(generator), 'gen', str(seed), variant])
        # The baseline uses narrow argv/ifstream. Relative ASCII paths also work
        # when Windows' system code page cannot encode the Japanese demonstration filename.
        (build / 'input.txt').write_bytes(inp)
        item = {'file': name, 'variant': variant, 'seed': seed}
        for folder in ['in', 'out', 'out_b']:
            dest = HERE / 'data' / folder / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            raw = inp if folder == 'in' else subprocess.check_output(
                [str(generator), 'solve', '0' if folder == 'out' else '1'], input=inp)
            dest.write_bytes(raw)
            item[folder + '_sha256'] = hashlib.sha256(raw).hexdigest()
            if folder != 'in':
                (build / 'output.txt').write_bytes(raw)
                score, _, error = subprocess.check_output(
                    [str(checker), 'input.txt', 'output.txt'], cwd=build, text=True).strip().partition('\t')
                if error:
                    raise RuntimeError(name + ': ' + error)
                item[folder + '_score'] = int(score)
                item[folder + '_turns'] = len(raw.splitlines())
                item[folder + '_operations'] = {
                    str(k): sum(line.startswith(str(k).encode() + b' ') for line in raw.splitlines())
                    for k in (1, 2, 3)}
        item['winner'] = 'A' if item['out_score'] > item['out_b_score'] else 'B' if item['out_b_score'] > item['out_score'] else 'tie'
        manifest.append(item)
        print(name, item['out_turns'], item['out_b_turns'], item['winner'], flush=True)
    if not {'A', 'B'} <= {row['winner'] for row in manifest}:
        raise RuntimeError('The walkthrough needs cases won by each solver')
    (HERE / 'data/manifest.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
