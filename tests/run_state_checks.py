from pathlib import Path
import subprocess,sys
root=Path(__file__).resolve().parents[1]
compiler=sys.argv[1] if len(sys.argv)>1 else 'g++'
build=root/'build/state';build.mkdir(parents=True,exist_ok=True)
names=['masters2024_qual','masters2024_final','masters2025_qual','masters2025_final','masters2026_qual','masters2026_final']
for number,name in enumerate(names,1):
 binary=build/(name+('.exe' if sys.platform=='win32' else ''))
 include='"../examples/'+name+'/problem.cpp"'
 subprocess.run([compiler,'-std=c++20','-O1','-Wall','-Wextra','-Wshadow','-Wconversion','-Wno-expansion-to-defined','-Werror','-DPROBLEM_FILE='+include,'-DEXAMPLE='+str(number),str(root/'tests/recording.cpp'),'-o',str(binary)]+(['-lshell32'] if sys.platform=='win32' else []),check=True)
 data=root/'tests/fixtures'/name
 subprocess.run([binary,data/'in/0000.txt',data/'out/0000.txt'],check=True)
print('six Masters snapshot/state checks passed')
