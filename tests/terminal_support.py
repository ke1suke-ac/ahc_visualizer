"""Small UTF-8 PTY driver shared by the Japanese and member-walkthrough tests."""
import codecs
import fcntl
import os
import pty
import select
import struct
import subprocess
import termios
import time
import pyte

class Terminal:
    def __init__(self, command, width=100, height=30):
        self.master, self.slave = pty.openpty()
        self.original = termios.tcgetattr(self.slave)
        self.screen = pyte.Screen(width, height)
        self.stream = pyte.Stream(self.screen)
        self.decoder = codecs.getincrementaldecoder('utf-8')('strict')
        self.resize(width, height)
        def attach():
            os.setsid()
            fcntl.ioctl(self.slave, termios.TIOCSCTTY, 0)
        self.proc = subprocess.Popen(command, stdin=self.slave, stdout=self.slave,
                                     stderr=self.slave, preexec_fn=attach)
    def resize(self, width, height):
        fcntl.ioctl(self.slave, termios.TIOCSWINSZ, struct.pack('HHHH', height, width, 0, 0))
        self.screen.resize(height, width)
    def read(self, seconds=.18):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if select.select([self.master], [], [], .01)[0]:
                try:
                    self.stream.feed(self.decoder.decode(os.read(self.master, 65536)))
                except OSError:
                    break
        return '\n'.join(self.screen.display)
    def wait(self, word):
        end = time.monotonic() + 10
        while time.monotonic() < end:
            text = self.read(.1)
            if word in text:
                return text
            if self.proc.poll() is not None:
                break
        raise AssertionError('missing ' + word + '\n' + text)
    def send(self, keys):
        os.write(self.master, keys)
        return self.read()
    def close(self):
        if self.proc.poll() is None:
            self.proc.kill()
        self.proc.wait(timeout=3)
        os.close(self.master)
        os.close(self.slave)
    def restored(self, expected=0):
        self.proc.wait(timeout=3)
        assert self.proc.returncode == expected
        assert termios.tcgetattr(self.slave) == self.original

