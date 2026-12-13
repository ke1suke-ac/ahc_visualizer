"""A real SIGINT during --dump must return 130 through the normal cancellation path."""
from pathlib import Path
import select
import signal
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
process = subprocess.Popen([sys.argv[1], str(root / 'templates/data/in/0000.txt'),
                            str(root / 'templates/data/out/0000.txt'), '--dump'],
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
try:
    assert select.select([process.stdout], [], [], 5)[0], 'headless viewer did not start'
    assert process.stdout.readline().strip() == 'READY'
    process.send_signal(signal.SIGINT)
    stdout, stderr = process.communicate(timeout=5)
    assert process.returncode == 130, (process.returncode, stdout, stderr)
finally:
    if process.poll() is None:
        process.kill()
        process.wait(timeout=5)
print('headless SIGINT: exit 130 passed')
