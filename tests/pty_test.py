"""Real Linux PTY: keys, resize, scalar wrapping, terminal restoration."""
import codecs
import os,pty,fcntl,termios,struct,subprocess,select,time,sys
from pathlib import Path
import pyte
root=Path(__file__).resolve().parents[1]
binary=Path(sys.argv[1]) if len(sys.argv)>1 else root/'build/masters2025_final'
data=root/'tests/fixtures/masters2025_final'
master,slave=pty.openpty()
original=termios.tcgetattr(slave)
def size(w,h):fcntl.ioctl(slave,termios.TIOCSWINSZ,struct.pack('HHHH',h,w,0,0))
size(80,24)
screen=pyte.Screen(80,24);stream=pyte.Stream(screen)
decoder=codecs.getincrementaldecoder("utf-8")("strict")
def attach_terminal():
 os.setsid();fcntl.ioctl(slave,termios.TIOCSCTTY,0)
p=subprocess.Popen([str(binary),str(data/'in'),str(data/'out'),'--page-step','1'],stdin=slave,stdout=slave,stderr=slave,preexec_fn=attach_terminal)
def drain(seconds=.18):
 end=time.monotonic()+seconds
 while time.monotonic()<end:
  if select.select([master],[],[],.02)[0]:
   try:stream.feed(decoder.decode(os.read(master,65536)))
   except OSError:break
 return '\n'.join(screen.display)
def send(s):os.write(master,s);return drain()
text=drain(1)
assert 'Frame 1/1' in text,text
assert 'p1x' in text and 'q2y' in text,text
assert 'Frame 0/1' in send(b'\x1b[5~')
# A CSI sequence may arrive in separate reads.
os.write(master,b'\x1b[');drain(.01);text=send(b'6~');assert 'Frame 1/1' in text,text
text=send(b'\t');assert 'Cases 3' in text,text
text=send(b'v');assert '0001.txt' in text,text
text=send(b'\t');assert 'Frame 1/1' in text,text
text=send(b'gq');assert p.poll() is None # q is text while editing
send(b'\x1b');send(b'm');text=drain();assert 'q2y' in text,text
send(b'\x1b')
size(40,12);screen.resize(12,40);text=drain();assert 'Enlarge' in text,text
size(80,24);screen.resize(24,80);drain()
send(b'q');p.wait(timeout=3)
assert p.returncode==1 # one invalid case in the folder
assert termios.tcgetattr(slave)==original,'termios not restored'
# A real Ctrl+C delivered through the PTY must restore terminal settings.
p=subprocess.Popen([str(binary),str(data/'in'),str(data/'out')],stdin=slave,stdout=slave,stderr=slave,preexec_fn=attach_terminal)
drain(1);os.write(master,b'\x03');drain();p.wait(timeout=3)
assert p.returncode==130,p.returncode
assert termios.tcgetattr(slave)==original,'termios not restored after SIGINT'
# An exception after terminal initialization must restore settings as well.
p=subprocess.Popen([str(binary),str(data/'missing'),str(data/'out')],stdin=slave,stdout=slave,stderr=slave,preexec_fn=attach_terminal)
drain(.5);p.wait(timeout=3)
assert p.returncode==2,p.returncode
assert termios.tcgetattr(slave)==original,'termios not restored after exception'
os.close(master);os.close(slave)
print('pty: keys, split CSI, dialogs, resize, exit, Ctrl+C, exception and termios restore passed')
