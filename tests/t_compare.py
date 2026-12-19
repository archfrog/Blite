import os, subprocess, sys, time, re
from harness import *
HERE=os.path.dirname(os.path.abspath(__file__))
def snap(e):
    rows=[]
    for y in range(e.rows):
        row=e.screen.buffer[y]
        rows.append(''.join(row[x].data for x in range(e.cols)) + '|' + ''.join('%s%s%d'%(row[x].fg[:2],row[x].bg[:2],int(row[x].bold)) for x in range(e.cols)))
    t='\n'.join(rows)
    t = re.sub(r'(bl 1\.3 — BRIEF light|blite \d+\.\d+(\.\d+)? — BRIEF Lite)\.  ', 'WELCOME', t)
    t = t.replace('/tmp/cmp_a', '/tmp/cmp_X').replace('/tmp/cmp_b', '/tmp/cmp_X')
    return t
def scenario(binary, name, args, cwd, steps, env=None, cols=100, rows=30):
    os.environ['BL_BIN']=binary
    # A build from before 1.7.0's borders has no such option, and looks like one without borders.
    known = subprocess.run([binary, '--no-borders', '--version'], capture_output=True).returncode == 0
    e=Ed(args, cwd=cwd, cols=cols, rows=rows, env=env, options='--no-borders' if known else ''); e.pump(0.8)
    shots=[]
    for s in steps:
        if isinstance(s, float): time.sleep(s); e.pump(0.1)
        elif s == 'SNAP': shots.append(snap(e))
        elif isinstance(s, tuple) and s[0]=='raw': os.write(e.fd, s[1]); e.pump(0.3)
        else: e.send(s, wait=0.15)
    shots.append(snap(e)); e.close(); return shots
S=[
 ('csharp', ['Program.cs'], os.path.join(HERE,'fixtures','s1'), ['SNAP', 'cpgdn', 'SNAP', alt('l'), 'up','up','up', 'SNAP', 'kp-', 'SNAP', 'cpgup', 'ins', 'SNAP']),
 ('python+rust', ['t.py','main.rs'], os.path.join(HERE,'fixtures','s2'), ['SNAP', alt('n'), 'SNAP', alt('b'), 'SNAP', 'esc', alt('f'), 'SNAP']),
 ('windows', ['Program.cs'], os.path.join(HERE,'fixtures','s1'), ['f3','down','f3','right', alt('n'), 'SNAP', 'f2','left','left','left','enter','SNAP','f4','up','SNAP','af2','SNAP',ctrl('z'),'\x1b[1;3P','SNAP']),
 ('search', ['Program.cs'], os.path.join(HERE,'fixtures','s1'), ['f5','string','enter','SNAP','sf5','SNAP','af5','SNAP','cf5','f6','STRING','enter','text','enter','y','n','g','SNAP',alt('u'),'SNAP']),
 ('macro+repeat', ['t.py'], os.path.join(HERE,'fixtures','s2'), ['f7','>','home','down','f7','f8','f8','SNAP',ctrl('r'),'3','down','SNAP',ctrl('r'),'4','x','SNAP']),
 ('help+marks', ['main.rs'], os.path.join(HERE,'fixtures','s2'), [alt('h'),'pgdn','pgdn','SNAP','esc',alt('c'),'down','right','right','right','SNAP','kp+','end','ins','SNAP',alt('a'),'down','SNAP','del','SNAP']),
 ('f10', ['Program.cs'], os.path.join(HERE,'fixtures','s1'), ['f10','tabs 5','enter','SNAP','f10','syntax off','enter','SNAP','f10','syntax python','enter','SNAP','f10','toupper','enter','SNAP','f10','bogus','enter','SNAP']),
 ('overstrike+virtual', ['t.py'], os.path.join(HERE,'fixtures','s2'), ['end','right','right','right','down','SNAP','X','SNAP',alt('i'),'home','abc','SNAP','bksp','bksp','SNAP','enter','SNAP']),
 ('mono+borders', ['--theme','mono','main.rs'], os.path.join(HERE,'fixtures','s2'), ['SNAP','\x1b[1;3P','SNAP']),
 ('exit prompt', ['t.py'], os.path.join(HERE,'fixtures','s2'), ['x', alt('x'), 'SNAP', 'n', ctrl('k'), 'SNAP', alt('w'), 'SNAP']),
]
if 'OLD_BIN' not in os.environ or 'NEW_BIN' not in os.environ:
    sys.exit('usage: OLD_BIN=path/to/blite NEW_BIN=path/to/other/blite python3 t_compare.py')
old=os.environ['OLD_BIN']; new=os.environ['NEW_BIN']
import shutil
bad=0
for name,args,cwd,steps in S:
    # fresh copies of the files for each run
    for b in (old,new):
        pass
    shutil.copytree(cwd, '/tmp/cmp_a', dirs_exist_ok=True); shutil.copytree(cwd, '/tmp/cmp_b', dirs_exist_ok=True)
    for f in os.listdir(cwd):
        if f.endswith('.bak'): continue
    a=scenario(old, name, args, '/tmp/cmp_a', steps)
    b=scenario(new, name, args, '/tmp/cmp_b', steps)
    shutil.rmtree('/tmp/cmp_a'); shutil.rmtree('/tmp/cmp_b')
    same = a==b
    if not same:
        bad+=1
        for i,(x,y) in enumerate(zip(a,b)):
            if x!=y:
                xl=x.split('\n'); yl=y.split('\n')
                for r,(p,q) in enumerate(zip(xl,yl)):
                    if p!=q: print(f'  {name} snap {i} row {r}:\n   old {p[:100]!r}\n   new {q[:100]!r}'); break
                break
    print(f'{name}: {"identical" if same else "DIFFERENT"} ({len(a)} screens)')
print('scenarios differing:', bad)
