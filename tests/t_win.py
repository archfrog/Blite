from harness import *
import os, shutil
d = suite_folder(); os.makedirs(d)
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

# Shift+Left and Shift+Right go to the window beside the current one, as Shift+Up and Shift+Down go to the one above or below;
# with no window on that side the current one stays. The current window is told by the buffer in it.
e = Ed(['--no-backups', '--no-restore', 'one.c', 'two.c'], cwd=d, cols=80, rows=20)
e.send('f3', 'right', alt('n'))  # one.c on the left, two.c on the right
def current(): return e.line(e.cursor()[0]).split('│')[0 if e.cursor()[1] < 40 else -1].split()[0]
print('after the split:', current(), e.cursor()[1] >= 40)
e.send('sleft'); print('Shift+Left:', current(), e.cursor()[1] < 40)
e.send('sleft'); print('Shift+Left again, no window there:', current(), e.cursor()[1] < 40)
e.send('sright'); print('Shift+Right:', current(), e.cursor()[1] >= 40)
e.send('sright'); print('Shift+Right again, no window there:', current(), e.cursor()[1] >= 40)
e.close()

# The current window's title, its path, is yellow (Mikael's choice, as BRIEF's "selected title color" could be), as its double line
# alone was hard to see in some terminals; on white, where no yellow can be read, orange or bright red, and bold and underlined
# without colors. Its line and the other windows' titles keep their colors.
for theme in 'brief', 'dark', 'light', 'mono':
    for colors in '16', '256':
        e = Ed(['--no-restore', '--theme', theme, '--colors', colors, 'one.c'], cwd=d, cols=60, rows=12)
        e.send('f3', 'down')
        def look(y):
            cell = e.screen.buffer[y][e.screen.display[y].index('one.c')]
            return '%s%s%s, line %s' % (cell.fg, ' bold' if cell.bold else '', ' underlined' if cell.underscore else '',
                                        e.screen.buffer[y][1].fg)
        other, current = [y for y, line in enumerate(e.screen.display) if 'one.c' in line]
        print('title colors, %s %s: current %s | other %s' % (theme, colors, look(current), look(other)))
        e.close()
