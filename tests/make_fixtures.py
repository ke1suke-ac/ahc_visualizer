from pathlib import Path
import random
project=Path(__file__).resolve().parents[1]
root=project/'tests/fixtures'
def write(name,cases):
 d=root/name;(d/'in').mkdir(parents=True,exist_ok=True);(d/'out').mkdir(exist_ok=True)
 for filename,inp,out in cases:
  (d/'in'/filename).write_text(inp);(d/'out'/filename).write_text(out)
n=10
layout='0 10\n'+('0'*9+'\n')*10+('0'*10+'\n')*9
board='\n'.join(' '.join(str(r*n+c+1) for c in range(n)) for r in range(n))+'\n'
write('masters2024_qual',[(f'{i:04}.txt',layout+board,'0 0 9 9\n'+out) for i,out in enumerate(['0 R L\n1 D U\n0 . .\n','1 U .\n','0 R L\n'*8])])
# Local tester input includes pre-generated noise: 5000 alphas and winds.
source=(project/'examples/masters2024_final/lib.original.hpp').read_text()
import re
max_t=int(re.search(r'MAX_T\s*=\s*([0-9]+)',source).group(1))
drone='1 1 0 0\n0 0\n1000 0\n2000 -1000 2000 1000\n'+'1\n'*max_t+'0 0\n'*max_t
write('masters2024_final',[('0000.txt',drone,'A 500 0\nA 0 0\nA 0 0\nA 0 0\n'),('0001.txt',drone,'S 1 0\n'),('0002.txt',drone.replace('1000 0\n','50000 0\n',1),'S 1 0\n')])
cave=['Aa' + '.'*18]+['.'*20 for _ in range(19)]
write('masters2025_qual',[(f'{i:04}.txt','20 1\n'+'\n'.join(cave)+'\n',out) for i,out in enumerate(['1 R\n2 L\n','1 U\n','1 R\n3 L\n'])])
garbage='1 1 1\n10 10\n100 100\n900 900\n'
initial='0 0 0 20 90 90 90 110\n'
write('masters2025_final',[('0000.txt',garbage,initial+'20 0 20 20 110 90 110 110\n'),('0001.txt',garbage,initial),('0002.txt',garbage,'')])
# Valid low-complexity example: one 4-step rotating robot on every cell.
n=20;walls=('0'*(n-1)+'\n')*n+('0'*n+'\n')*(n-1)
patrol=f'{n} 0 1 1000\n'+walls
robots=''.join(f'1 {r} {c} U\nR 0 R 0\n' for r in range(n) for c in range(n))
write('masters2026_qual',[('0000.txt',patrol,f'{n*n}\n'+robots+walls),('0001.txt',patrol,'1\n1 0 0 U\nR 0 R 0\n'+walls)])
n=10;target=[[0]*n for _ in range(n)];target[0][0]=1;target[0][1]=2
painting=f'{n} 2 2\n'+'\n'.join(' '.join(map(str,r)) for r in target)+'\n'
write('masters2026_final',[(f'{i:04}.txt',painting,out) for i,out in enumerate(['0 1 0 0 1\n1 0 1 0 0 0\n0 0 0 1 2\n2 1\n','0 0 0 0 1\n','0 1 0 0 1\n1 0 1 0 -1 0\n'])])
