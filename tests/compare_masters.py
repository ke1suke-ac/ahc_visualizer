"""Compare original / no-op observer / recording observer using bundled fixtures."""
from pathlib import Path
import subprocess,sys,tempfile,random
root=Path(__file__).resolve().parents[1]
build=Path(sys.argv[1]) if len(sys.argv)>1 else root/'build/linux_gcc'
compiler=sys.argv[2] if len(sys.argv)>2 else 'g++'
passed=0
for d in sorted((root/'examples').glob('masters*')):
    if not (d/'lib.original.hpp').is_file():
        continue  # Walkthroughs reuse a model; their data has a separate manifest/checker.
    bins=[]
    for suffix,extra in [('original',['-DUSE_ORIGINAL']),('noop',[])]:
        binary=build/(d.name+'_'+suffix+('.exe' if sys.platform=='win32' else ''))
        subprocess.run([compiler,'-std=c++20','-O1','-Wall','-Wextra','-Wshadow','-Wconversion','-Wno-expansion-to-defined','-Werror',*extra,str(d/'baseline.cpp'),'-o',str(binary)],check=True)
        bins.append(binary)
    fixture=root/'tests/fixtures'/d.name
    fixture_pairs=[(p,folder/'out'/p.name) for folder in [fixture,d/'data'] for p in sorted((folder/'in').glob('*.txt'))]
    with tempfile.TemporaryDirectory() as work:
        # Long legal move sequences and errors at different offsets, deterministic seeds.
        if d.name=='masters2024_qual':
            inp=fixture/'in/0000.txt'
            for seed in range(20):
                rng=random.Random(seed);r1=c1=0;r2=c2=9;actions=[]
                for t in range(50):
                    directions=[]
                    for r,c in [(r1,c1),(r2,c2)]:
                        possible=[('.',0,0)]+[(a,dr,dc) for a,dr,dc in [('U',-1,0),('D',1,0),('L',0,-1),('R',0,1)] if 0<=r+dr<10 and 0<=c+dc<10]
                        directions.append(rng.choice(possible))
                    a,dr,dc=directions[0];r1+=dr;c1+=dc;b,dr,dc=directions[1];r2+=dr;c2+=dc
                    actions.append(f'{rng.randrange(2)} {a} {b}\n')
                op=Path(work)/f'{seed}.txt';op.write_text('0 0 9 9\n'+''.join(actions));fixture_pairs.append((inp,op))
        for inp,out in fixture_pairs:
            expected=subprocess.check_output([bins[0],inp,out],text=True,encoding="utf-8")
            noop=subprocess.check_output([bins[1],inp,out],text=True,encoding="utf-8")
            assert expected==noop,(d.name,inp,'noop changed result')
            binary=build/(d.name+('.exe' if sys.platform=='win32' else ''))
            result=subprocess.run([binary,inp,out,'--dump'],text=True,encoding="utf-8",capture_output=True)
            assert result.returncode in (0,1),(d.name,result.stderr)
            row=result.stdout.splitlines()[0].split('\t');score,error=expected.rstrip('\n').split('\t',1)
            assert row[2]==('INVALID' if error else 'VALID'),(d.name,row,expected)
            if row[4]!='-':assert row[4]==score,(d.name,row,expected)
            if not error:assert row[4]!='-'
            if error:assert row[6]==error,(d.name,row,error)
            passed+=1
print(f'masters comparison: {passed} cases passed (original/noop/recorded)')
