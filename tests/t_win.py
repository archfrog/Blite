from harness import *
import os, shutil
d='/tmp/t3'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
open(d+'/one.c','w').write('\n'.join(f'one line {i}' for i in range(1,60))+'\n')
open(d+'/two.c','w').write('\n'.join(f'two line {i}' for i in range(1,60))+'\n')
e = Ed(['--no-backups','one.c','two.c'], cwd=d)
e.send('f3','down')          # split horizontally, new window below
e.send('f3','right')         # split the new window vertically
e.send(alt('n'))             # next buffer in this window
e.show('three windows')
e.send('f2','left'); e.send('left','left','left','left','enter')
e.show('resized vertical edge left by 4')
e.send('sup'); e.send(alt('e')); e.type('new.txt'); e.send('enter')
e.show('top window edits new file')
e.send('sdown'); e.send('f4','up')
e.show('deleted the top window')
e.send('af2'); e.show('zoomed'); e.send(ctrl('z'))
e.send(alt('b')); e.show('buffer list'); e.send('esc')
e.resize(70, 20); e.show('terminal resized')
e.close()
