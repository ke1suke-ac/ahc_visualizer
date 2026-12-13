"""Interactive A/B, history, sampling, reload success/failure and resizing."""
import codecs
import fcntl
import os
from pathlib import Path
import pty
import re
import select
import shutil
import struct
import subprocess
import sys
import tempfile
import termios
import time
import pyte
from terminal_support import Terminal as ViewerTerminal
ROOT = Path(__file__).resolve().parents[1]
BUILD = Path(sys.argv[1]).resolve()
HOME, END = b'\x1b[H', b'\x1b[F'
class Terminal:
    def __init__(self, *args):
        self.master, self.slave = pty.openpty()
        self.before = termios.tcgetattr(self.slave)
        self.screen = pyte.Screen(160, 40)
        self.stream = pyte.Stream(self.screen)
        self.decoder = codecs.getincrementaldecoder('utf-8')('strict')
        self.resize(160, 40)
        def attach():
            os.setsid()
            fcntl.ioctl(self.slave, termios.TIOCSCTTY, 0)
        self.process = subprocess.Popen([str(BUILD/'ahc026'), *map(str,args)], stdin=self.slave, stdout=self.slave, stderr=self.slave, preexec_fn=attach)
        self.expect('Final score: 8886')
        if len(args) > 2 and not str(args[2]).startswith('--'): self.expect('Final score: 9161')
    def resize(self,w,h):
        fcntl.ioctl(self.slave, termios.TIOCSWINSZ, struct.pack('HHHH',h,w,0,0))
        self.screen.resize(h,w)
    def read(self, seconds=.15):
        until=time.monotonic()+seconds
        while time.monotonic()<until:
            if select.select([self.master],[],[],.01)[0]:
                try: self.stream.feed(self.decoder.decode(os.read(self.master,65536)))
                except OSError: break
        return '\n'.join(self.screen.display)
    def send(self, keys):
        os.write(self.master, keys)
        return self.read()
    def expect(self,*values):
        until=time.monotonic()+8
        while time.monotonic()<until:
            text=self.read()
            if all(v in text for v in values): return text
            if self.process.poll() is not None: break
        raise AssertionError(f'missing {values}:\n{text}')
    def frames(self, shared, left, right):
        text=self.read()
        found=[int(frame) for frame,_ in re.findall(r'Frame (\d+)/(\d+)',text)]
        assert found==[shared,left,right],(found,text)
    def close(self):
        self.send(b'q'); self.process.wait(timeout=5)
        assert self.process.returncode == 0
        assert termios.tcgetattr(self.slave)==self.before
        os.close(self.master); os.close(self.slave)
with tempfile.TemporaryDirectory() as temp:
    root=Path(temp)
    for folder in ('in','out','out_b'): shutil.copytree(ROOT/'examples/ahc026/data'/folder, root/folder)
    (root/'out'/'unmatched.txt').write_text('1 0\n')
    t=Terminal(root/'in',root/'out',root/'out_b','--save-every','10')
    text=t.expect('focus=A/left','Raw 367/367','Raw 343/343')
    for line in text.splitlines():
        if 'Raw ' in line: assert 'Frame ' in line and 'Turn ' in line,line
    t.send(b']'); text=t.expect('Grid 初期配置'); assert text.count('Grid 初期配置')==2
    t.send(b'b]'); text=t.expect('Grid 山を縦に表示'); assert text.count('Grid 山を縦に表示')==2
    t.send(b'[b['); text=t.expect('Grid 山ごとの箱'); assert text.count('Grid 山ごとの箱')==2
    t.send(HOME); t.frames(0,0,0)
    t.send(b'b'+b'l'); t.expect('focus=B/right'); t.frames(1,1,1)
    t.send(b'g3\r'); t.frames(3,3,3)
    t.send(b'T10\r'); t.frames(1,1,1)
    t.send(b'e'); t.expect('Events: Enter jump','20個搬出')
    t.send(b'\r'); t.expect('Event: 20個搬出')
    t.send(b't'); text=t.expect('History: all scalars','消費体力','搬出済','Turn','Info')
    assert 'min=max' not in text
    header = text.splitlines()[2]
    assert header.count('Frame') == 1 and header.count('Turn') == header.count('Info') == 2
    assert header.count('1:消費体力') == header.count('2:搬出済') == 2
    t.send(b'o'); text = t.expect('箱の個数','山の個数')
    assert text.splitlines()[2].count('箱の個数') == text.splitlines()[2].count('山の個数') == 2
    t.send(b'u'+HOME+b'b'); t.expect('focus=A/left','History: all scalars','b OUT')
    t.send(b'b'); t.expect('focus=B/right','History: all scalars')
    t.send(HOME+b'm'); t.expect('Frame 0/','Provisional score =','Case parameters','Frame scalars')
    t.send(b'\x1b'+b'\r'); t.frames(0,0,0)
    t.send(b' '); t.expect('PLAY'); t.send(b' ')
    frames=[int(frame) for frame,_ in re.findall(r'Frame (\d+)/(\d+)',t.read())]
    assert len(frames)==3 and frames[0]==frames[1]==frames[2],frames
    t.send(b'c'+b'g2\r'+b'c'); t.frames(2,2,2)
    t.send(HOME+b't'); t.resize(45,16); t.expect('History: all scalars')
    t.send(b'ooo'); text = t.expect('columns 4/8','消費体力')
    assert text.splitlines()[2].count('消費体力') == 2
    t.send(b'm'); t.expect('Provisional score')
    t.send(b'\x1b'+b'\x1b'); t.resize(160,40); t.frames(0,0,0)
    t.send(b'\t'); t.expect('A/B cases','Winner','8886','9161')
    t.send(b'm'); t.expect('B-A = 275','Final score = 8886','Final score = 9161')
    t.send(b'm?'); t.expect('A/B CASES','diff descending')
    t.send(b'?/nomatch\r\r'); t.expect('No cases match')
    t.send(b'/\r')
    t.send(b'sdiff desc\r'+HOME); t.expect('sort=diff')
    t.send(b'\r'); t.expect('0002.txt')
    t.send(b'\t'+b'sname asc\r'+HOME+b'\r'); t.expect('0000.txt')
    original=(root/'out'/'0000.txt').read_bytes()
    (root/'out'/'0000.txt').write_bytes((root/'out_b'/'0000.txt').read_bytes())
    t.send(b'r'); t.expect('Reloaded 0000.txt','Final score: 9161')
    (root/'out'/'0000.txt').rename(root/'out'/'0000.off')
    t.send(b'r'); t.expect('Reload failed; showing PREVIOUS results:','Final score: 9161')
    (root/'out'/'0000.off').rename(root/'out'/'0000.txt')
    (root/'out'/'0000.txt').write_text('1 0\n')
    t.send(b'r'); t.expect('INVALID','Reloaded 0000.txt')
    (root/'out'/'0000.txt').write_bytes(original)
    for folder in ('in','out','out_b'):
        shutil.copyfile(root/folder/'0001.txt',root/folder/'0003.txt')
    t.send(b'R'); t.expect('Reloaded all cases','Final score: 8886')
    t.send(b'\t'); t.expect('0003.txt')
    t.send(b'\r'); t.resize(60,18); t.expect('focus=B/right')
    t.send(b'b'); t.expect('focus=A/left')
    t.resize(160,40); t.expect('Final score: 8886','Final score: 9161')
    t.close()
data=ROOT/'examples/ahc026/data'
t=Terminal(data/'in',data/'out',data/'out_b','--save-every','10','--memory-mib','9')
for key in (b'r',b'R'):
    t.send(key)
    t.expect('Reload failed; showing PREVIOUS results:', 'memory budget', 'Final score: 8886', 'Final score: 9161')
t.close()
t=Terminal(data/'in',data/'out')
t.send(b'+\t/0001\rsv\r')
t.expect('search=0001')
t.send(b'vR'); t.expect('Reloaded all cases','Cases 1','search=0001','grid=')
t.send(b'\t'); t.send(b'm'); t.expect('Provisional score'); t.send(b'\x1b'); t.expect('20 fps')
t.send(b'\t/nomatch\r\r'); t.expect('No cases match')
t.close()
with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    data = ROOT / 'examples/masters2026_qual/data'
    original = (data / 'out/0000.txt').read_text(encoding='utf-8')
    lines = original.splitlines()
    robots = int(lines[0])
    states = int(lines[1].split()[0])
    fewer = '\n'.join([str(robots - 1), *lines[states + 2:]]) + '\n'
    for folder in ('in', 'out', 'out_b'):
        (root / folder).mkdir()
        for name in ('00_same.txt', '01_different.txt'):
            source = data / ('in' if folder == 'in' else 'out') / '0000.txt'
            shutil.copyfile(source, root / folder / name)
    (root / 'out_b/01_different.txt').write_text(fewer, encoding='utf-8')
    viewer = ViewerTerminal([str(BUILD / 'masters2026_qual'), str(root / 'in'),
                             str(root / 'out'), str(root / 'out_b')], 330, 36)
    try:
        viewer.wait('Frame 0/1000')
        viewer.send(b'\t')
        text = viewer.wait('A:robots')
        assert 'B:robots' in text and 'A:N' not in text and 'B:N' not in text
        viewer.send(b'/00_same\r')
        text = viewer.wait('search=00_same')
        assert 'A:robots' in text and 'B:robots' in text
        viewer.send(b'/\r' + END)
        (root / 'out_b/01_different.txt').write_text(original, encoding='utf-8')
        viewer.send(b'r')
        text = viewer.wait('Reloaded 01_different.txt')
        assert 'robots' in text and 'A:robots' not in text and 'B:robots' not in text
        (root / 'out_b/01_different.txt').write_text('invalid\n', encoding='utf-8')
        viewer.send(b'r')
        text = viewer.wait('B:robots')
        assert 'A:robots' in text and 'OK/INV' in text
        for folder in ('in', 'out', 'out_b'):
            (root / folder / '01_different.txt').unlink()
        viewer.send(b'R')
        text = viewer.wait('Reloaded all cases')
        assert 'robots' in text and 'A:robots' not in text and 'B:robots' not in text
        viewer.send(b'q')
        viewer.restored(0)
    finally:
        viewer.close()
print('workbench PTY: A/B, static columns, event/history, reload, memory budget, resize and terminal restoration passed')
