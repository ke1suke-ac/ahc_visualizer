"""Exercise the feature demos in a real Linux terminal (requires pyte)."""
import codecs
import fcntl
import os
from pathlib import Path
import pty
import re
import select
import struct
import subprocess
import sys
import termios
import time

import pyte

ROOT = Path(__file__).resolve().parents[1]
BUILD = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else ROOT / "build/local"
HOME, END, PGUP, PGDN = b"\x1b[H", b"\x1b[F", b"\x1b[5~", b"\x1b[6~"


class Terminal:
    def __init__(self, name, *options):
        self.master, self.slave = pty.openpty()
        self.original = termios.tcgetattr(self.slave)
        self.screen = pyte.Screen(100, 30)
        self.stream = pyte.Stream(self.screen)
        self.decoder = codecs.getincrementaldecoder("utf-8")("strict")
        self.resize(100, 30)
        data = ROOT / "examples" / name / "data"
        def attach():
            os.setsid()
            fcntl.ioctl(self.slave, termios.TIOCSCTTY, 0)
        self.process = subprocess.Popen([str(BUILD / name), str(data / "in"), str(data / "out"), *options],
                                        stdin=self.slave, stdout=self.slave, stderr=self.slave, preexec_fn=attach)
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline:
            text = self.read(.1)
            if "Frame " in text:
                break
            if self.process.poll() is not None:
                raise AssertionError("viewer exited before displaying a frame:\n" + text)
        else:
            raise AssertionError("viewer did not finish loading:\n" + text)

    def resize(self, width, height):
        fcntl.ioctl(self.slave, termios.TIOCSWINSZ, struct.pack("HHHH", height, width, 0, 0))
        self.screen.resize(height, width)

    def read(self, seconds=.14):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if select.select([self.master], [], [], .01)[0]:
                try:
                    self.stream.feed(self.decoder.decode(os.read(self.master, 65536)))
                except OSError:
                    break
        return "\n".join(self.screen.display)

    def send(self, keys):
        os.write(self.master, keys)
        return self.read()

    def has(self, *words):
        # Input is processed between draws. Wait for the expected screen, not a fixed CPU delay.
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            text = self.read(.05)
            if all(word in text for word in words):
                return text
            if self.process.poll() is not None:
                break
        missing = [word for word in words if word not in text]
        raise AssertionError(f"missing {missing!r}:\n{text}")

    def close(self, expected=0):
        self.send(b"q")
        self.process.wait(timeout=3)
        assert self.process.returncode == expected, self.process.returncode
        assert termios.tcgetattr(self.slave) == self.original
        os.close(self.master)
        os.close(self.slave)


t = Terminal("scalar_features")
t.has("Frame 80/80", "PAUSE", "completed", "worker_0", "jobs7")
t.send(HOME + PGDN)
t.has("Frame 7/80")
t.send(b"g17\r")
t.has("Frame 17/80")
t.send(b"np")
t.has("Frame 17/80", "0000.txt")
t.send(b"\t")
text = t.has("jobs", "machines", "completed", "total")
assert "min_job" not in text and "int64_max" not in text, text
t.send(b"v")
text = t.has("jobs", "machines", "worker_0")
assert "min_job" not in text and "fmt_NaN" not in text, text
t.send(b"s p1 desc\r" + HOME)
t.has("0002.txt", "208")
t.send(b"s name asc\r" + HOME + b"\t")
t.has("Frame 17/80", "0000.txt")
t.send(b"m")
t.has("18446744073709551615", "-9223372036854775808", "worker_0_long_load_label", "undefined = -", "fmt_NaN = NaN", "v11 =")
t.send(PGDN)
t.has("worker_6_long_load_label")
t.send(b"?")
t.has("DETAIL:")
t.send(b"\x1b")
t.has("worker_6_long_load_label")
t.send(b"\x1b")
t.resize(60, 16)
t.read(.3)
t.has("scalars 1/4", "Case parameters 1/2", "min_job")
t.send(b"J")
t.has("Case parameters 2/2", "sum_jobs", "lowerbound", "mean_job", "Frame 17/80", "scalars 1/4")
t.send(b"K")
t.has("Case parameters 1/2", "min_job")
t.send(b"j")
t.has("scalars 2/4")
t.send(b"k")
t.has("scalars 1/4")
t.send(b"j" * 20)
t.read(.5)
t.has("scalars 4/4")
t.send(b"k")
t.has("scalars 3/4")
t.send(b"k" * 20)
t.read(.5)
t.has("scalars 1/4")
t.resize(100, 30)
t.read(.2)
t.send(END + b"+")
t.has("20 fps")
t.send(b"-")
t.has("10 fps")
t.send(b" ")
text = t.has("PLAY")
assert 0 <= int(re.search(r"Frame (\d+)/", text).group(1)) < 80
t.send(b" ")
t.has("PAUSE")
t.send(b"?")
t.has("PgUp/PgDn: +/-7")
t.send(b"\x1b")
t.close()

t = Terminal("scalar_features", "--page-step", "13")
t.send(HOME + PGDN)
t.has("Frame 13/80")
t.close()

t = Terminal("grid_features")
t.has("Frame 279/279", "Grid map", "1.0000")
t.send(HOME + PGDN)
t.has("Frame 10/279")
t.send(HOME + b"i0 0\r")
text = t.has("marker: Robot", "marker: Start")
assert "marker: ." not in text, text
t.send(b"\x1b]")
t.has("Grid visits-frontier")
t.send(PGDN + b"xsd")
t.send(b"]")
t.has("Grid signed-offset", "0,0", "0,1")
t.send(b"i0 0\r")
t.has("formatted:")
t.send(b"\x1b]")
t.has("Grid column-visits")
t.send(b"]")
t.has("Grid char32", "→")
t.send(b"i0 2\r")
t.has("value: →")
t.send(b"\x1b")
t.close()

t = Terminal("composite_cells")
t.has("Frame 279/279", "Grid cells", "last=")
t.send(HOME + b"i0 0\r")
t.has("formatted:", "n=1", "last=0", "color value: 1", "marker: P")
t.send(b"\x1b]" + PGDN)
t.has("Frame 10/279", "Grid column-tuples", "cells=")
t.send(b"]")
t.has("Grid recent-visits")
t.send(HOME + b"i0 0\r")
t.has("formatted:", "0")
t.send(b"\x1b]")
t.has("Grid static-pairs", "open")
t.send(b"i0 0\r")
t.has("formatted:", "open", "marker: P")
t.send(b"\x1b\tv")
t.has("static-pairs", "0000.txt")
t.close()

t = Terminal("case_gallery")
t.has("00_grid.txt", "Frame 60/60")
t.send(b"\t")
t.has("Cases 40 filter=0")
t.send(b"f")
t.has("Cases 24 filter=1")
t.send(b"f")
t.has("Cases 8 filter=2")
t.send(b"f")
t.has("Cases 4 filter=3")
t.send(b"f/03_window\r\t")
t.has("Frame 0/60", "WINDOW END")
t.send(b"\t\r")
t.has("Frame 60/60")
t.send(b"\t/\rv/02_other\r")
t.has("No grid named board")
t.send(b"/01_scalar\r")
text = t.has("seed", "amount", "ratio")
assert "step" not in text, text
t.send(b"/05_partial\r\r")
t.has("Frame 11/11", "INVALID", "PARTIAL")
t.send(b"\t/08_error\r\r")
t.has("Frame 7/7", "UNKNOWN", "PARTIAL", "grid shape/type changed")
t.send(b"\t/\rvs score desc\r")
# The leading space in a sort expression is accepted by the parser.
t.send(HOME)
t.has("Final score: 4860", "30_window.txt")
t.send(PGDN)
t.has("Cases 40")
t.send(b"sname asc\r" + HOME)
t.has("00_grid.txt")
t.send(b"v")
t.resize(80, 24)
t.read(.2)
t.send(b"o")
t.has("ratio")
t.send(b"u")
t.has("amount")
t.close(1)
print("feature PTY: static/frame scalar pages, list visibility, static sorting, formats, defaults/overrides, playback, grids, inspectors, case filters/sort/cards and partial states passed")
