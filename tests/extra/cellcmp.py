import os, sys, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from harness import *
binary, theme, colors, cwd, f, keys = sys.argv[1:7]
os.environ['BL_BIN']=binary
e=Ed(['--no-restore','--tab-width=4','--theme',theme,'--colors',colors,f], cwd=cwd, cols=100, rows=24); e.pump(0.8)
for k in keys.split(','):
    if k: e.send(eval(k)); e.pump(0.3)
s=e.screen
for y in range(s.lines):
    row=s.buffer[y]
    print(''.join(row[x].data for x in range(s.columns)))
    print('|'.join('%s/%s/%d'%(row[x].fg,row[x].bg,row[x].bold) for x in range(s.columns)))
e.close()
