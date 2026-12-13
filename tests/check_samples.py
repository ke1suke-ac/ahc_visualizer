"""Validate the generated solutions, final states, provenance hashes and intentional gallery errors."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import subprocess

ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--build',type=Path,default=ROOT/'build/local')
parser.add_argument('--compiler',default='g++')
args=parser.parse_args();args.build=args.build.resolve()
suffix='.exe' if os.name=='nt' else ''
manifest=json.loads((ROOT/'docs/sample_manifest.json').read_text(encoding="utf-8"))
for item in manifest:
    data=ROOT/'examples'/item['problem']/'data'
    for kind in ['input','output']:
        raw=(data/('in' if kind=='input' else 'out')/item['file']).read_bytes()
        assert hashlib.sha256(raw).hexdigest()==item[kind+'_sha256'],(item['problem'],item['file'],kind)
    if 'official_rust_score' in item:
        assert item['score']==item['official_rust_score']
names=['masters2024_qual','masters2024_final','masters2025_qual','masters2025_final','masters2026_qual','masters2026_final','ahc034','ahc050','grid_features','composite_cells','grid_summaries']
state_dir=args.build/'generated_states';state_dir.mkdir(parents=True,exist_ok=True)
for index,name in enumerate(names,1):
    binary=state_dir/(name+suffix)
    subprocess.run([args.compiler,'-std=c++20','-O1','-Wall','-Wextra','-Wshadow','-Wconversion','-Wno-expansion-to-defined','-Werror',
                    '-DPROBLEM_FILE="../examples/'+name+'/problem.cpp"','-DEXAMPLE='+str(index),str(ROOT/'tests/generated_state.cpp'),'-o',str(binary)]
                   +(['-lshell32'] if os.name=='nt' else []),check=True)
    data=ROOT/'examples'/name/'data'
    filenames=([p.name for p in sorted((data/'in').glob('*.txt'))] if name in ('grid_features','composite_cells','grid_summaries')
               else [item['file'] for item in manifest if item['problem']==name])
    for filename in filenames:
        subprocess.run([str(binary),str(data/'in'/filename),str(data/'out'/filename)],check=True,stdout=subprocess.DEVNULL)
    print(name+': '+str(len(filenames))+' generated state checks passed',flush=True)
gallery=ROOT/'examples/case_gallery/data'
result=subprocess.run([str(args.build/('case_gallery'+suffix)),str(gallery/'in'),str(gallery/'out'),'--dump'],capture_output=True,text=True,encoding="utf-8")
assert result.returncode==1
rows=[line.split('\t') for line in result.stdout.splitlines() if line.startswith('CASE\t')]
assert len(rows)==40
for row in rows:
    if '_partial' in row[1]:assert row[2]=='INVALID' and row[3]=='PARTIAL' and row[5]=='12'
    elif '_invalid' in row[1]:assert row[2]=='INVALID' and row[3]=='FINAL'
    elif '_error' in row[1]:assert row[2]=='UNKNOWN' and row[3]=='PARTIAL' and row[5]=='8' and 'shape/type changed' in row[6]
    elif '_unknown' in row[1]:assert row[2]=='UNKNOWN' and row[3]=='FINAL'
    elif '_window' in row[1]:assert row[2]=='VALID' and row[3]=='WINDOW END'
    else:assert row[2]=='VALID' and row[3]=='FINAL'
assert 'input-only=1 output-only=1' in result.stderr
memory=ROOT/'examples/ahc034/data'
result=subprocess.run([str(args.build/('ahc034'+suffix)),str(memory/'in'),str(memory/'out'),'--memory-mib','1','--dump'],capture_output=True,text=True,encoding="utf-8")
assert result.returncode==3 and 'memory budget' in result.stderr
print('24 generated cases, 9 grid/composite/summary feature cases, 40 gallery cases, hashes and memory-limit diagnostic passed')
