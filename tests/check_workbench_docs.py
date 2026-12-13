"""Compile/run the complete standalone programs copied directly from CUSTOMIZE.md."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--compiler',default='g++')
p.add_argument('--output',type=Path,default=ROOT/'build/workbench_docs')
p.add_argument('--windows-target',action='store_true')
p.add_argument('--compile-only',action='store_true')
a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
blocks=dict(re.findall(r'\*\*コード ([A-Z0-9_]+)（[^\n]+）\*\*\n\n```cpp\n(.*?)\n```',(ROOT/'docs/CUSTOMIZE.md').read_text(encoding="utf-8"),re.S))
(a.output/'in.txt').write_text('3 4 3 4 2 5\n')
(a.output/'a.txt').write_text('0 0 0 0\n')
(a.output/'b.txt').write_text('0 1 2 2\n')
windows=a.windows_target or os.name=='nt'
results=[]
for name,frames in [('LAZY_MINIMAL',3),('PADDING_MINIMAL',2),('COORDINATE_MINIMAL',3),('RAW_ARRAY_MINIMAL',4),('SUMMARY_MINIMAL',1),('SUMMARY_TYPED',1),('SUMMARY_PADDING',1),('SUMMARY_STATIC',2)]:
    source=a.output/(name+'.cpp');source.write_text(blocks[name]+'\n',encoding="utf-8")
    binary=a.output/(name+('.exe' if windows else ''))
    cmd=[a.compiler,'-std=c++20','-O0','-Wall','-Wextra','-Wshadow','-Wconversion','-Wno-expansion-to-defined','-Werror','-I',str(ROOT),str(source),'-o',str(binary)]
    if windows: cmd+=['-lshell32']
    subprocess.run(cmd,check=True)
    if not a.compile_only:
        run=subprocess.run([str(binary.resolve()),str(a.output/'in.txt'),str(a.output/'a.txt'),str(a.output/'b.txt'),'--dump'],text=True,encoding="utf-8",capture_output=True,check=True)
        records=[line.split('\t') for line in run.stdout.splitlines() if line.startswith('CASE\t')]
        assert len(records)==2 and all(int(row[5])==frames for row in records),run.stdout
        if name=='LAZY_MINIMAL': assert [r[4] for r in records]==['14','7']
        (a.output/(name+'.log')).write_text(run.stdout+run.stderr,encoding="utf-8")
    results.append(name)
    print('PASS '+name,flush=True)
(a.output/'result.json').write_text(json.dumps({'compiler':a.compiler,'programs':results,'executed':not a.compile_only,'status':'passed'},indent=2)+'\n')
