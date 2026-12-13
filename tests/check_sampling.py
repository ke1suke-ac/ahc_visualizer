"""Compare retained states/operation annotations with an unsampled replay."""
import argparse
import os
from pathlib import Path
import subprocess
ROOT = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--compiler', default='g++')
p.add_argument('--build', type=Path, default=ROOT/'build/sampling')
a = p.parse_args()
a.build = a.build.resolve(); a.build.mkdir(parents=True, exist_ok=True)
for name in ['masters2024_qual', 'masters2025_qual', 'masters2026_final', 'masters2026_qual', 'ahc026']:
    binary = a.build/(name+('.exe' if os.name == 'nt' else ''))
    source = '"../examples/'+name+'/problem.cpp"'
    command = [a.compiler, '-std=c++20', '-O1', '-Wall', '-Wextra', '-Wshadow', '-Wconversion',
               '-Wno-expansion-to-defined', '-Werror', '-DPROBLEM_FILE='+source,
               str(ROOT/'tests/sampling.cpp'), '-o', str(binary)]
    if os.name == 'nt': command.append('-lshell32')
    subprocess.run(command, check=True)
    data = ROOT/'examples'/name/'data'
    for inp in sorted((data/'in').glob('*.txt')):
        subprocess.run([str(binary), str(inp), str(data/'out'/inp.name)], check=True)
    if name == 'masters2026_final':
        # Legal operations ending before the image is complete: INVALID FINAL, not PARTIAL.
        truncated = a.build/'incomplete.txt'
        lines = (data/'out/0000.txt').read_text().splitlines()
        truncated.write_text('\n'.join(lines[:-1])+'\n')
        subprocess.run([str(binary), str(data/'in/0000.txt'), str(truncated)], check=True)
print('sampling: 16 cases at two intervals passed')
