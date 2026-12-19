from harness import *
import os, re, shutil

# Borders on all sides of the windows (the default): shared between neighbors, a double line around the current one, and Alt+F1,
# --no-borders and borders = no for titles only. The other suites run without borders.
d='/tmp/t9'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
for n in 'abc':
    open(d+'/'+n+'.c','w').write('int %s;\n\treturn;\n' % n * 40)
AF1 = '\x1b[1;3P'
def start(*keys, cols=60, rows=16, args=['a.c','b.c','c.c'], options='', cwd=d):
    global e
    e = Ed(args, cwd=cwd, cols=cols, rows=rows, options=options)
    e.send(*keys)
def show(what, *keys, **kw):
    start(*keys, **kw)
    print('-----', what, 'cursor', e.cursor())
    for row in e.screen.display[:-1]: print(row.rstrip())
    e.close()

show('one window', rows=7)
show('left', 'f3', 'left', alt('n'), rows=8)
show('up', 'f3', 'up', alt('n'), rows=10)
show('three windows', 'f3', 'right', alt('n'), 'f3', 'down', alt('n'))
show('the left one current', 'f3', 'right', alt('n'), 'f3', 'down', alt('n'), 'f1', 'left')
show('the top one current', 'f3', 'down', alt('n'), 'f3', 'right', alt('n'), 'f1', 'up')
show('four windows', 'f3', 'right', 'f3', 'down', 'f1', 'left', 'f3', 'down')
show('resized', 'f3', 'right', 'f2', 'left', 'right', 'right', 'right', 'enter', rows=7)
show('deleted', 'f3', 'right', 'f4', 'left', rows=7)
show('zoomed', 'f3', 'right', alt('n'), 'af2', rows=7)
show('Alt+F1', 'f3', 'right', alt('n'), AF1, rows=7)
show('Alt+F1 twice', 'f3', 'right', alt('n'), AF1, AF1, rows=7)
show('modified, narrow', 'x', cols=22, rows=6)
show('too small for borders', cols=16, rows=5)
show('just large enough', cols=17, rows=4)
show('--no-borders', rows=6, options='--no-borders')
for setting in ('no', 'yes'):
    open(d+'/.blite.cfg','w').write('[settings]\nborders = %s\n' % setting)
    start(rows=8, args=['-n', 'a.c']); print('borders =', setting, '|', e.line(1)); e.close()
os.remove(d+'/.blite.cfg')

# The text area: the cursor and scrolling stay inside the borders, and a wide character or a block does not run over them.
start('cpgdn', rows=10); print('end of file', e.cursor(), e.line(7), '|', e.line(8)[:3]); e.close()
open(d+'/w.txt','w').write('x' * 57 + '日y\n' + 'z' * 200 + '\n')
start(args=['w.txt'], rows=7)
assert [e.screen.display[1][0], e.screen.display[1].rstrip()[-1]] == ['║', '║'], e.line(1)
e.send('down', 'end'); assert e.cursor() == (2, 58), e.cursor()
assert e.screen.buffer[2][0].data == '║' and e.screen.buffer[2][59].data == '║', e.line(2)
e.send('home', alt('l'))
block = [e.screen.buffer[2][x].bg for x in (0, 1, 58, 59)]
assert block[1] == block[2] and block[0] != block[1] and block[3] != block[1], block
e.close()
# Page Down moves by the rows of text there are: 16 rows less the status line and two borders.
start('pgdn'); assert re.search(r'Line: (1[234])  ', e.status()), e.status(); print('Page Down', e.status().strip()); e.close()
# Moving between windows in all four directions.
start('f3', 'right', 'f3', 'down', 'f1', 'left', 'f3', 'down'); at = [e.cursor()]
for key in ('right', 'up', 'left', 'down'):
    e.send('f1', key); at.append(e.cursor())
print('moving', at); e.close()
