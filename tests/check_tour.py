"""Verify walkthrough provenance, all 24 answers and sampled metrics against complete recorded boards."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import unicodedata

ROOT = Path(__file__).resolve().parents[1]
BUILD = Path(sys.argv[1]).resolve()
SUFFIX = '.exe' if sys.platform == 'win32' else ''
VERIFY = BUILD / ('tour_test' + SUFFIX)
VIEWER = BUILD / ('masters2025_qual_tour' + SUFFIX)
DATA = ROOT / 'examples/masters2025_qual_tour/data'
rows = json.loads((DATA / 'manifest.json').read_text(encoding='utf-8'))
assert len(rows) == 12
assert rows[0]['file'] == min(row['file'] for row in rows) == '00_C_seed0.txt'
assert (DATA / 'in' / rows[0]['file']).read_text().count('@') == 200
assert [sum(row['winner'] == value for row in rows) for value in ('A', 'B', 'tie')] == [3, 5, 4]
for kind in ('in', 'out', 'out_b'):
    assert {p.name for p in (DATA / kind).glob('*.txt')} == {row['file'] for row in rows}
for row in rows:
    for kind in ('in', 'out', 'out_b'):
        raw = (DATA / kind / row['file']).read_bytes()
        assert hashlib.sha256(raw).hexdigest() == row[kind + '_sha256']
    for kind in ('out', 'out_b'):
        for step in (1, 10):
            text = subprocess.check_output([str(VERIFY), '--verify', str(DATA / 'in' / row['file']),
                                            str(DATA / kind / row['file']), str(step)], text=True)
            score, last, count = map(int, text.split())
            assert score == row[kind + '_score'] and last == row[kind + '_turns'], (row['file'], kind)
            assert count == last + 1 if step == 1 else 1 < count < last + 1
print('Tour: 24 valid solutions, hashes, complete/sampled states, scores, metrics and summaries passed')

# Exercise the guide's noninteractive startup options with the same real input/output pair.
name = rows[0]['file']
paths = [str(DATA / folder / name) for folder in ('in', 'out', 'out_b')]
help_text = subprocess.check_output([str(VIEWER), '--help'], text=True, encoding='utf-8')
assert '--ambiguous-width' in help_text and '--page-step' in help_text
for width in (1, 2):
    run = subprocess.run([str(VIEWER), *paths, '--dump', '--ambiguous-width', str(width),
                          '--cell-width', '4', '--cell-height', '2', '--grid-lines', '--fps', '2',
                          '--width', '100', '--height', '30'], text=True, encoding='utf-8',
                         capture_output=True, check=True)
    assert len([line for line in run.stdout.splitlines() if line.startswith('CASE\t')]) == 2
run = subprocess.run([str(VIEWER), '--dump', '--no-grid-lines', '--', *paths],
                     capture_output=True, check=True)
for value in ('0', '3'):
    run = subprocess.run([str(VIEWER), *paths, '--dump', '--ambiguous-width', value], capture_output=True)
    assert run.returncode != 0
run = subprocess.run([str(VIEWER), *paths, '--memory-mib', '1', '--dump'], capture_output=True)
assert run.returncode == 3 and b'memory' in run.stderr.lower()
print('Tour: documented dump/help, file arguments, width/layout, FPS and memory-budget options passed')

# Match the fixed Unicode 15.0 tables when the optional Python reference uses that version.
if unicodedata.unidata_version == '15.0.0':
    text = subprocess.check_output([str(VERIFY), '--symbol-map'], text=True)
    supported = 0
    for line in text.splitlines():
        code, narrow, wide = map(int, line.split())
        if not narrow:
            continue
        ch = chr(code)
        assert unicodedata.category(ch)[0] in 'LNSPZ', (hex(code), 'unsafe category')
        eaw = unicodedata.east_asian_width(ch)
        assert narrow == (2 if eaw in ('W', 'F') else 1), hex(code)
        assert wide == (2 if eaw in ('W', 'F', 'A') else 1), hex(code)
        supported += 1
    print(f'Unicode 15.0: {supported} supported BMP code points checked in both width modes')
else:
    print('Unicode table reference skipped: Python uses', unicodedata.unidata_version)
