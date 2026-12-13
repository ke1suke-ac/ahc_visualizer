"""Real PTY regression for UTF-8 output, wide glyph replacement and Japanese UI."""
from pathlib import Path
import subprocess
import sys
from terminal_support import Terminal

ROOT = Path(__file__).resolve().parents[1]
BUILD = Path(sys.argv[1]).resolve()

t = Terminal([str(BUILD/'japanese_test'), '--paint'])
try:
    t.wait('日本語ABC')
    assert t.screen.buffer[0][0].data == '日'
    assert t.screen.buffer[0][2].data == '本'
    assert t.screen.buffer[0][6].data == 'A'
    t.send(b'a'); t.wait('Xあ語ABC')
    assert t.screen.buffer[0][0].data == ' '
    assert t.screen.buffer[0][1].data == 'X'
    assert t.screen.buffer[0][2].data == 'あ'
    assert t.screen.buffer[0][4].data == '語'
    t.send(b'a'); t.wait('ABCDEFGHIJKL')
    assert [t.screen.buffer[0][i].data for i in range(12)] == list('ABCDEFGHIJKL')
    t.send(b'a'); t.restored()
finally:
    t.close()

data = ROOT/'examples/japanese/data'
command = [str(BUILD/'japanese'), str(data/'in'), str(data/'out')]
dump = subprocess.run(command + ['--dump', '--case', '0000_小さい盤面.txt'], capture_output=True, check=True)
text = dump.stdout.decode('utf-8', 'strict')
assert 'CASE\t0000_小さい盤面.txt' in text and '探索完了' in text and '行数' in text
t = Terminal(command)
try:
    text = t.wait('Frame 279/279')
    assert '0000_小さい盤面.txt' in text and '移動回数' in text and '探索完了' in text
    t.send(b'\x1b[H'); t.wait('Frame 0/279')
    before = [(y,x) for y,row in t.screen.buffer.items() for x,c in row.items() if c.data == '人']
    assert len(before) == 1
    t.send(b'\x1b[C'); t.wait('Frame 1/279')
    y,x = before[0]
    assert t.screen.buffer[y][x].data == '道'
    t.send(b']'); t.wait('Grid 訪問回数')
    assert '訪問' in t.read()
    t.send(b'i0 0\r'); t.wait('訪問')
    t.send(b'\x1b'); t.send(b'm'); t.wait('訪問済セル数')
    t.send(b'?'); t.wait('DETAIL:'); t.send(b'\x1b'); t.wait('訪問済セル数')
    t.send(b'\x1b'); t.send(b']'); t.wait('Grid 記号一覧（対応）')
    symbols = t.read()
    assert all(c in symbols for c in ['－', '｜', '〇', '￥', '｡'])
    assert 'U+' not in symbols
    t.send(b'i5 6\r'); t.wait('value: 〇'); t.send(b'\x1b')
    t.send(b']'); t.wait('Grid 記号一覧（幅1/2）')
    symbols = t.read()
    assert all(c in symbols for c in ['─', '→', '○', '×', '※'])
    assert 'U+' not in symbols
    t.send(b'i2 0\r'); t.wait('value: ○'); t.send(b'\x1b')
    t.send(b']'); t.wait('Grid 記号一覧（1列）')
    assert '✓' in t.read()
    t.send(b']'); t.wait('Grid 文字幅の確認')
    assert '日本語幅' in t.read()
    t.send(b']'); t.wait('Grid 記号一覧（コード表記）')
    assert 'U+1F600' in t.read() and 'U+3099' in t.read()
    t.send(b']'); t.wait('Grid 罫線の例')
    symbols = t.read()
    assert '+-------+' in symbols and '| ..@.. |' in symbols and '┌───────┐' in symbols
    t.send(b'[[[[[['); t.wait('Grid 訪問回数')
    t.send(b'\t'); t.wait('Cases 3')
    assert '小さい盤面' in t.read()
    t.send(b'v'); t.wait('小さい盤面')
    t.send(b'\t')
    for w,h in [(61,20), (41,12), (80,24), (100,30)]:
        t.resize(w,h); text = t.read(.3)
        assert '0000_小さい盤面.txt' in text and '\ufffd' not in text
    t.send(b'q'); t.restored()
finally:
    t.close()
print('Japanese PTY: wide overwrites, UTF-8, paths, symbols, fallback codes, ASCII borders, details, cards and resize passed')
