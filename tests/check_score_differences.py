from pathlib import Path
import argparse, os, random, subprocess, math
root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description="Check exact differences and mixed comparisons against Python integers")
parser.add_argument('--compiler',default='g++')
parser.add_argument('--build',type=Path,default=root/'build/differences')
args=parser.parse_args();args.build.mkdir(parents=True,exist_ok=True)
src=args.build/'difference_probe.cpp';binary=src.with_suffix('.exe' if os.name=='nt' else '')
src.write_text('''#include "ahc_visualizer.hpp"
int main() {
 char a, b; std::string x,y; double pivot;
 while (std::cin >> a >> x >> b >> y >> pivot) {
  ahcvis::Value av=a=='i'?ahcvis::Value{static_cast<std::int64_t>(std::stoll(x))}:ahcvis::Value{static_cast<std::uint64_t>(std::stoull(x))};
  ahcvis::Value bv=b=='i'?ahcvis::Value{static_cast<std::int64_t>(std::stoll(y))}:ahcvis::Value{static_cast<std::uint64_t>(std::stoull(y))};
  auto d=ahcvis::detail::ScoreDifference::between(av,bv);
  std::cout<<d.text()<<" "<<d.compare_real(static_cast<long double>(pivot))<<"\\n";
 }
}
''')
subprocess.run([args.compiler,'-std=c++20','-O0','-Wall','-Wextra','-Wshadow','-Wconversion','-Wno-expansion-to-defined','-Werror','-I',str(root),str(src),'-o',str(binary.resolve())]+(['-lshell32'] if os.name=='nt' else []),check=True)
rng=random.Random(41297);cases=[]
pivots=[0.0,-0.5,0.5,float(2**64),math.nextafter(float(2**64),0),math.nextafter(float(2**64),math.inf),-float(2**64),1e300,-1e300]
for i in range(1000):
 a=rng.choice('iu');b=rng.choice('iu')
 x=rng.randrange(-2**63,2**63) if a=='i' else rng.randrange(2**64)
 y=rng.randrange(-2**63,2**63) if b=='i' else rng.randrange(2**64)
 cases.append((a,x,b,y,rng.choice(pivots)))
run=subprocess.run([str(binary.resolve())],input=''.join(f'{a} {x} {b} {y} {p}\n' for a,x,b,y,p in cases),text=True,capture_output=True,check=True)
for case,line in zip(cases,run.stdout.splitlines(),strict=True):
 a,x,b,y,p=case;value,cmp=map(int,line.split());assert value==y-x and cmp==((y-x>p)-(y-x<p)),(case,line)
print('1000 integer differences and mixed comparisons matched Python arbitrary-precision integers')
