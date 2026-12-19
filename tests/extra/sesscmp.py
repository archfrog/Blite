import os, sys, shutil
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from harness import *
binary, d = sys.argv[1:3]
os.environ['BL_BIN']=binary
shutil.rmtree(d, ignore_errors=True); os.makedirs(d+'/sub')
for i in range(1,4):
    open(f'{d}/f{i}.txt','w').write('\n'.join(f'file {i} line {j}' for j in range(1,60))+'\n')
open(f'{d}/sub/x.c','w').write('int main(void)\n{\n    return 0;\n}\n')
open(f'{d}/.blite.cfg','w').close()   # Blite 2.0 keeps a session only with a project file
e=Ed(['--tab-width=4','f*.txt','sub/*.c'], cwd=d, cols=90, rows=24); e.pump(0.8)
print(e.text())
e.send(alt('n')); e.pump(0.2)      # next buffer
e.send('\x1b[6~'); e.send('\x1b[B'); e.send('\x1b[C'); e.pump(0.2)
e.send(alt('2')); e.pump(0.1)      # bookmark 2
e.send(alt('n')); e.pump(0.2)
e.send(alt('x')); e.pump(0.3); print(e.text()); e.wait_exit()
print(open(d+'/.blite.cfg').read())
e=Ed([], cwd=d, cols=90, rows=24); e.pump(0.8)
print(e.text()); print(e.cursor())
e.send(alt('j')); e.send('2'); e.pump(0.3); print(e.text()); print(e.cursor())
e.send(alt('b')); e.pump(0.3); print(e.text())
e.close()
