"""Real-terminal summary toggling, paired panes, inspection, clipping and reload."""
import codecs
import fcntl
import os
from pathlib import Path
import pty
import select
import shutil
import struct
import subprocess
import sys
import tempfile
import termios
import time
import pyte
ROOT=Path(__file__).resolve().parents[1]
BUILD=Path(sys.argv[1]).resolve()
class Terminal:
    def __init__(self,*args):
        self.master,self.slave=pty.openpty()
        self.before=termios.tcgetattr(self.slave)
        self.screen=pyte.Screen(180,40)
        self.stream=pyte.Stream(self.screen)
        self.decoder=codecs.getincrementaldecoder('utf-8')('strict')
        self.resize(180,40)
        def attach():
            os.setsid();fcntl.ioctl(self.slave,termios.TIOCSCTTY,0)
        self.process=subprocess.Popen([str(BUILD/'grid_summaries'),*map(str,args)],stdin=self.slave,stdout=self.slave,stderr=self.slave,preexec_fn=attach)
        self.expect('Final score: 279')
    def resize(self,w,h):
        fcntl.ioctl(self.slave,termios.TIOCSWINSZ,struct.pack('HHHH',h,w,0,0));self.screen.resize(h,w)
    def read(self):
        until=time.monotonic()+.15
        while time.monotonic()<until:
            if select.select([self.master],[],[],.01)[0]:
                try:self.stream.feed(self.decoder.decode(os.read(self.master,65536)))
                except OSError:break
        return '\n'.join(self.screen.display)
    def send(self,keys):os.write(self.master,keys);return self.read()
    def expect(self,*values):
        until=time.monotonic()+8
        while time.monotonic()<until:
            text=self.read()
            if all(v in text for v in values):return text
            if self.process.poll() is not None:break
        raise AssertionError(f'missing {values}:\n{text}')
    def close(self):
        self.send(b'q');self.process.wait(timeout=5)
        assert self.process.returncode==0
        assert termios.tcgetattr(self.slave)==self.before
        os.close(self.master);os.close(self.slave)
with tempfile.TemporaryDirectory() as temp:
    root=Path(temp)
    for kind in ('in','out'):shutil.copytree(ROOT/'examples/grid_summaries/data'/kind,root/kind)
    (root/'b').mkdir()
    route=(root/'out/0000.txt').read_text().splitlines()
    (root/'b/0000.txt').write_text('\n'.join(route[:30])+'\n')
    t=Terminal(root/'in',root/'out',root/'b')
    text=t.expect('Final score: 30','summaries:on')
    assert text.count('summaries:on')==2,text
    t.send(b'i0 0\r');t.expect('訪問合計 = 28','訪問済 = 22','合計 = 12')
    t.send(b'\x1b'+b'z');text=t.expect('summaries:off');assert text.count('summaries:off')==2
    t.send(b'bz');text=t.expect('summaries:on');assert text.count('summaries:on')==2
    t.send(b'\x1b[H'+b'g5\r');text=t.expect('Frame 5/279','Frame 5/30')
    t.send(b']');text=t.expect('Grid 構造体');assert text.count('Grid 構造体')==2
    t.send(b'i0 0\r');t.expect('Row 0 summaries','壁 =','Column 0 summaries','平均 =')
    t.send(b'\x1b'+b']');t.expect('下が0行目')
    t.send(b']');t.expect('静的地形')
    t.send(b'i0 0\r');t.expect('壁 = 0')
    t.send(b'\x1b');t.resize(45,14);t.expect('Summaries:')
    text=t.send(b'z');assert 'Summaries:' not in text,text
    t.resize(180,40);text=t.expect('summaries:off');assert text.count('summaries:off')==2
    (root/'b/0000.txt').write_text('\n'.join(route[:20])+'\n')
    t.send(b'r');text=t.expect('Reloaded 0000.txt','Final score: 20','summaries:off')
    assert text.count('summaries:off')==2
    t.send(b'z'+b'\x1b[F');t.expect('Frame 279/279','Frame 20/20')
    t.send(b'[[['+b'i0 0\r')
    rr=cc=0;visits={(0,0):1}
    for action in route[:20]:
        dr,dc={'U':(-1,0),'D':(1,0),'L':(0,-1),'R':(0,1)}[action]
        rr+=dr;cc+=dc;visits[rr,cc]=visits.get((rr,cc),0)+1
    total=sum(v for (r,c),v in visits.items() if r==0)
    t.expect(f'訪問合計 = {total}')
    t.send(b'\x1b');t.close()
    t=Terminal(root/'in',root/'out')
    t.send(b'\tv');t.expect('grid=','訪問合計')
    t.send(b'z');text=t.read();assert '訪問合計' not in text,text
    t.send(b'z');t.expect('訪問合計');t.close()
print('summary PTY: A/B toggle, synchronized frames, typed/padded/static grids, whole-axis inspection, resize, reload and cards passed')
