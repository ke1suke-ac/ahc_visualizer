"""Compare both AHC026 solvers against independently generated expected scores."""
import json
from pathlib import Path
import subprocess
import sys
ROOT=Path(__file__).resolve().parents[1]
binary=Path(sys.argv[1]).resolve()
data=ROOT/'examples/ahc026/data'
expected=json.loads((data/'expected.json').read_text())
for stride in (1,10,1000000):
    result=subprocess.run([str(binary),str(data/'in'),str(data/'out'),str(data/'out_b'),'--save-every',str(stride),'--dump'],text=True,encoding="utf-8",capture_output=True,check=True)
    rows=[line.split('\t') for line in result.stdout.splitlines() if line.startswith('CASE\t')]
    assert len(rows)==6
    for index,row in enumerate(rows):
        item=expected[index%3]['shortest' if index<3 else 'later']
        assert row[2]=='VALID' and row[3]=='FINAL' and int(row[4])==item['score'],row
        if stride==1: assert int(row[5])==item['operations']+1
print('AHC026: six independent scores agree at three save intervals')
