"""Exercise the member walkthrough through actual terminal input, including both width policies."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import unicodedata
import pyte.screens
from terminal_support import Terminal

ROOT = Path(__file__).resolve().parents[1]
BUILD = Path(sys.argv[1]).resolve()
TOUR = ROOT / 'examples/masters2025_qual_tour'
DATA = TOUR / 'data'
BIN = BUILD / 'masters2025_qual_tour'
HOME, END = b'\x1b[H', b'\x1b[F'
UP, DOWN, LEFT, RIGHT = b'\x1b[A', b'\x1b[B', b'\x1b[D', b'\x1b[C'
PGUP, PGDN, ESC = b'\x1b[5~', b'\x1b[6~', b'\x1b'
observed = []


def expect(t, *words):
    until = time.monotonic() + 15
    while time.monotonic() < until:
        text = t.read(.1)
        if all(word in text for word in words):
            return text
        if t.proc.poll() is not None:
            break
    raise AssertionError(f'missing {words}:\n{text}')


def expect_origin(t, row, col):
    """Read both row/column headings from the terminal, independent of the link indicator."""
    until = time.monotonic() + 8
    while time.monotonic() < until:
        text = t.read(.1)
        headings = [y for y, line in enumerate(text.splitlines()) if line.count('Grid 滞在回数') == 2]
        if not headings:
            continue
        y = headings[0]
        def first_number(x, offset):
            line = t.screen.buffer[y + offset]
            return ''.join(line[i].data for i in range(x, x + 12)).split()[:1]
        starts = (0, (t.screen.columns - 1) // 2 + 1)
        if all(first_number(x, 1) == [str(col)] and first_number(x, 2) == [str(row)] for x in starts):
            return
    raise AssertionError(f'expected both grid origins at ({row}, {col}):\n{text}')


def expect_visit_highlights(t, enabled):
    until = time.monotonic() + 8
    while time.monotonic() < until:
        text = t.read(.1)
        headers = [y for y, line in enumerate(text.splitlines()) if line.count('Grid 滞在回数') == 2]
        if not headers:
            continue
        first = headers[0] + 2
        width = (t.screen.columns - 1) // 2
        counts = []
        for start in (0, width + 1):
            cells = (t.screen.buffer[y][x] for y in range(first, first + 20)
                     for x in range(start, start + width))
            counts.append(sum(cell.data.isdigit() and cell.fg == 'brightmagenta' for cell in cells))
        if counts == ([1, 1] if enabled else [0, 0]):
            return
    raise AssertionError(f'expected visit highlights enabled={enabled}:\n{text}')


def command(data=DATA, ab=True, extra=()):
    return [str(BIN), str(data / 'in'), str(data / 'out'),
            *([str(data / 'out_b')] if ab else []), *extra]


def done(t, code=0):
    t.send(b'q')
    t.restored(code)


t = Terminal(command(), 160, 48)
try:
    expect(t, 'Frame 1367/1367', 'Frame 1309/1309', '3870915', '3933463')
    t.send(HOME); expect(t, 'Frame 0/1367', 'Frame 0/1309')
    t.send(RIGHT + RIGHT + LEFT + b'lh'); expect(t, 'Frame 1/1367', 'Frame 1/1309')
    t.send(PGDN); expect(t, 'Frame 11/1367', 'Frame 11/1309')
    t.send(PGUP); expect(t, 'Frame 1/1367')
    t.send(b'g300\x7f\r'); expect(t, 'Frame 30/1367', 'Frame 30/1309')
    t.send(b'T10\r'); expect(t, 'Frame 10/1367', 'Frame 10/1309')
    t.send(b'g999' + ESC); expect(t, 'Frame 10/1367')
    t.send(b'+'); expect(t, '20 fps'); t.send(b'-'); expect(t, '10 fps')
    t.send(b' '); expect(t, 'PLAY'); t.send(b' '); expect(t, 'PAUSE')
    t.send(b'bc'); expect(t, 'focus=B/right'); t.send(b'c')
    t.send(b']'); text = expect(t, 'Grid 滞在回数'); assert text.count('Grid 滞在回数') == 2
    t.send(b'sd'); expect_origin(t, 1, 1)
    t.send(b'bYd'); expect_origin(t, 1, 2)
    t.send(b'cwa'); expect(t, 'c split'); t.send(b'c'); expect_origin(t, 0, 1)
    t.resize(60, 24); expect(t, 'focus=A/left', 'Grid 滞在回数')
    t.send(b'bs'); expect(t, 'focus=B/right')
    t.resize(160, 48); expect_origin(t, 1, 1)
    t.send(b'wa'); expect_origin(t, 0, 0)
    t.resize(88, 15); expect(t, 'Case parameters 1/3', 'Frame scalars 1/7')
    t.send(b'Jj'); text = expect(t, 'Case parameters 2/3', 'Frame scalars 2/7')
    assert text.count('Case parameters 2/3') == text.count('Frame scalars 2/7') == 2
    t.send(b'Kk'); t.resize(160, 48); expect_origin(t, 0, 0)
    # The first move visits column 19, just beyond the initial 19 visible columns.
    t.send(HOME + RIGHT + b'd'); expect_origin(t, 0, 1)
    t.send(b'x'); expect_visit_highlights(t, True)
    t.send(b'bx'); expect_visit_highlights(t, False)
    t.send(b'ba'); expect_origin(t, 0, 0)
    t.send(b'z'); text = expect(t, 'summaries:off'); assert text.count('summaries:off') == 2
    t.send(b'zi0 0\r'); expect(t, 'Row 0 summaries', '滞在計', 'Column 0 summaries')
    t.send(ESC); t.send(b'['); text = expect(t, 'Grid 洞窟'); assert text.count('Grid 洞窟') == 2
    t.send(b'm'); expect(t, 'Case parameters'); t.send(END); expect(t, '転がす操作'); t.send(PGDN + HOME + DOWN + UP)
    t.send(b'?'); expect(t, 'DETAIL:'); t.send(ESC); expect(t, 'Case parameters'); t.send(ESC)
    t.send(HOME + b'}'); text = expect(t, 'Event:'); assert 'Frame 0/1367' not in text
    t.send(b'{'); expect(t, 'Frame 0/1367')
    t.send(b'e'); expect(t, 'Events'); t.send(END + HOME + DOWN + b'm'); expect(t, '鉱石回収')
    t.send(ESC + PGDN + PGUP + b'\r'); expect(t, 'Grid 洞窟')
    t.send(b't'); text = expect(t, 'History: all scalars', 'Info', '0..1367', '0..1309')
    header = text.splitlines()[2]
    assert header.count('Frame') == 1 and 'Turn' not in header
    assert header.count('1:回収済') == header.count('Info') == 2
    t.send(HOME + DOWN + RIGHT); text = expect(t, 'columns 2/2', '>1 ', '初期鉱石')
    assert text.splitlines()[2].count('p2:初期鉱石') == 2
    t.send(LEFT + PGDN + PGUP + END); text = expect(t, 'columns 1/2', '>1367 ')
    end = next(line for line in text.splitlines() if line.startswith('>1367 '))
    assert '3870915' in end and set(end.split('|')[1]) <= set(' -') and '-' in end.split('|')[1]
    t.send(b'm'); expect(t, '[B]', 'No frame 1367')
    t.send(b'b'); expect(t, '[A]', 'Frame 1367/1367')
    t.send(ESC + b'='); text = expect(t, '>1309 ', 'focus=A/left')
    common = next(line for line in text.splitlines() if line.startswith('>1309 '))
    assert '3933463' in common.split('|')[1]
    t.send(b'o?'); expect(t, 'A/B HISTORY', 'last Frame recorded by both')
    t.send(ESC); expect(t, 'columns 2/2', '>1309 ')
    t.resize(41, 12); text = expect(t, 'columns 7/12', '>1309 ')
    assert text.splitlines()[2].count('5:移動操作') == 2
    t.send(b'b'); text = expect(t, 'focus=B/right', '>1309 ')
    assert text.splitlines()[2].count('5:移動操作') == 2
    t.send(b'm'); expect(t, 'Frame 1309/1309')
    t.send(b'b'); expect(t, 'Frame 1309/1367')
    t.send(ESC); t.resize(160, 48); expect(t, 'columns 2/2', 'focus=A/left')
    t.send(b'u' + HOME + b'\r'); expect(t, 'Grid 洞窟', 'Frame 0/1367', 'Frame 0/1309')
    observed.append('shared history, paired columns and row details, redundant Turn, last common Frame, missing frames')
    observed.append('paired frames/playback, focus/split, grid coordinates, change highlighting and scalar pages, summaries, inspection, events/history')
    t.send(b'\t'); text = expect(t, 'A/B cases', '種類数', '初期鉱石', '初期岩')
    for label in ('種類数', '初期鉱石', '初期岩'):
        assert text.count(label) == 1 and 'A:' + label not in text and 'B:' + label not in text
    for state in ('A wins', 'B wins', 'invalid/unknown/error', 'all'):
        t.send(b'f'); expect(t, 'filter=' + state)
        if state == 'invalid/unknown/error': expect(t, 'No cases match')
    t.send(b'/not_found\r'); expect(t, 'No cases match'); t.send(b'\r'); expect(t, 'A/B cases')
    t.send(b'/\r'); t.send(b'sdiff desc\r'); expect(t, 'sort=diff desc')
    for spec in (b'a desc', b'b desc', b'name asc'):
        t.send(b's' + spec + b'\r'); expect(t, 'sort=' + spec.decode())
    t.send(b'ojuk' + DOWN + UP + END + HOME + b'm'); expect(t, 'B-A =', 'Winner = B')
    t.send(ESC + b'?'); expect(t, 'A/B CASES'); t.send(PGDN + PGUP + END + HOME + ESC)
    t.send(b'\t'); expect(t, 'Frame 0/1367'); t.send(b'n'); expect(t, '01_C_seed2.txt'); t.send(b'p')
    t.resize(60, 20); expect(t, 'focus=A/left'); t.send(b'b'); expect(t, 'focus=B/right')
    t.resize(160, 48); expect(t, 'Grid 洞窟'); observed.append('A/B table, filters, sorting, search, resize')
    done(t)
finally:
    t.close()

t = Terminal(command(ab=False), 100, 30)
try:
    expect(t, 'Frame 1367/1367')
    t.send(b'\tv'); expect(t, 'grid=洞窟'); t.send(b']]'); expect(t, 'grid=初期配置')
    t.send(b'SDWAou'); t.send(b'm'); expect(t, '初期鉱石'); t.send(ESC + b'v')
    for spec in (b'score desc', b'1 asc', b'p3 desc', b'name asc'):
        t.send(b's' + spec + b'\r'); expect(t, 'Cases 12')
    t.send(END + HOME + PGDN + PGUP + b'jk'); t.send(b'/00_C_\r'); expect(t, 'Cases 1 filter=0', 'search=00_C_')
    t.send(b'/\r' + HOME + b'\r'); expect(t, 'Frame 1367/1367')
    t.send(HOME + b'cb]'); expect(t, 'Two views', 'grid=independent'); t.send(b'Y'); expect(t, 'grid=linked')
    t.send(b'c'); t.resize(44, 14); text = expect(t, 'Case parameters', 'Frame scalars')
    t.send(b'J'); expect(t, 'Case parameters 2/'); t.send(b'K')
    t.send(b'j'); expect(t, 'Frame scalars 2/'); t.send(b'k')
    t.resize(35, 10); expect(t, 'Enlarge terminal'); t.resize(100, 30); expect(t, 'Grid')
    done(t); observed.append('single-OUT table/cards, sorting, two views, scalar pages, minimum size')
finally:
    t.close()

normal_width = pyte.screens.wcwidth
for width in (1, 2):
    # Emulate a terminal whose ambiguous characters occupy the selected width.
    pyte.screens.wcwidth = lambda ch, width=width: width if unicodedata.east_asian_width(ch) == 'A' and normal_width(ch) > 0 else normal_width(ch)
    t = Terminal(command(ab=False, extra=('--case', '00_C_seed0.txt', '--ambiguous-width', str(width))), 100, 40)
    try:
        expect(t, 'Grid 洞窟'); t.send(HOME)
        text = expect(t, '■', '●', '人')
        assert '·' not in text and 'U+' not in text
        t.send(b']]'); expect(t, 'Grid 初期配置', 'Ａ', '■', '●')
        t.send(b']'); expect(t, 'Grid 初期配置')
        t.send(b'[[['); expect(t, 'Grid 洞窟')
        done(t)
    finally:
        t.close()
pyte.screens.wcwidth = normal_width
observed.append('cave glyphs in both width modes, terrain visibility, three-grid navigation')

with tempfile.TemporaryDirectory() as work:
    session = Path(work) / 'session'
    def change(action):
        subprocess.run([sys.executable, str(TOUR / 'session.py'), action, '--directory', str(session)],
                       check=True, stdout=subprocess.DEVNULL)
    change('prepare')
    t = Terminal(command(session), 160, 48)
    try:
        expect(t, 'Frame 1367/1367'); change('update'); t.send(b'r'); expect(t, 'Reloaded 00_C_seed0.txt', 'Frame 1309/1309')
        change('restore'); t.send(b'r'); expect(t, 'Frame 1367/1367')
        change('add'); t.send(b'R\t'); expect(t, '12_added.txt')
        t.send(HOME + b'\r'); expect(t, '00_C_seed0.txt')
        change('break'); t.send(b'r'); expect(t, 'PREVIOUS results')
        change('restore'); t.send(b'r'); expect(t, 'Reloaded 00_C_seed0.txt')
        done(t)
    finally:
        t.close()
    change('prepare'); change('checks')
    t = Terminal(command(session, ab=False), 100, 30)
    try:
        expect(t, 'Frame 1367/1367'); t.send(b'\t'); expect(t, 'Cases 14')
        t.send(b'f'); expect(t, 'Cases 12 filter=1'); t.send(b'f'); expect(t, 'Cases 1 filter=2', '90_invalid.txt')
        t.send(b'f'); expect(t, 'Cases 1 filter=3', '91_error.txt'); t.send(b'm'); expect(t, 'Unexpected EOF')
        t.send(ESC); done(t, 1)
    finally:
        t.close()
observed.append('reload current/all, add case, preserve prior results on failure, validity/error filters')

t = Terminal(command(ab=False, extra=('--case', '00_C_seed0.txt', '--page-step', '25', '--save-every', '10')), 100, 30)
try:
    expect(t, 'Raw 1367/1367'); t.send(HOME + PGDN); expect(t, 'Frame 25/')
    t.send(PGUP); expect(t, 'Frame 0/'); t.send(b'T10\r'); expect(t, 'Turn 10')
    t.send(b'T1\r'); expect(t, 'turn not saved')
    t.send(b'\x03'); t.restored(130)
finally:
    t.close()
observed.append('custom page step, sampling, turn lookup, Ctrl+C terminal restoration')
(BUILD / 'tour_pty.json').write_text(json.dumps({'status': 'passed', 'observed': observed}, indent=2) + '\n')
print('Tour PTY:', '; '.join(observed))
