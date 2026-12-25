from harness import *
import os, shutil

# The cursor's shape: an underline in insert mode and a full block in overstrike, blinking over the text and steady in virtual
# space (past the end of a line, inside a tab, below the end of the file). The Linux console can't stop its cursor blinking, so
# there virtual space adds its steady software cursor, a gray cell. pyte doesn't keep the shape: harness.cursor_shape() reads
# what was sent.
d = '/tmp/t_cursor'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
open(d + '/c.txt', 'w').write('ab\tc\n日本\n')
NAMES = {'3': 'insert', '1': 'overstrike', '4': 'insert, steady', '2': 'overstrike, steady',     # xterm's DECSCUSR
         '?3': 'insert', '?6': 'overstrike',                                                       # the Linux console
         '?115;0;112': 'insert, in a steady gray cell', '?118;0;112': 'overstrike, in a steady gray cell'}
def shape(console):
    value = e.cursor_shape()
    return NAMES.get(('?' if console else '') + value, value)
for term in 'xterm-256color', 'linux':
    console = term == 'linux'
    print('---', term)
    e = Ed(['--no-restore', 'c.txt'], cwd=d, cols=80, rows=12, env={'TERM': term})
    def at(label, *keys):
        e.send(*keys); print('%-40s %s' % (label, shape(console)))
    at('on a character')
    at('at the end of the line', 'end')
    at('past the end of the line', 'right')
    at('back on the text', 'home', 'right', 'right')
    at('at the start of a tab')
    at('inside the tab', 'right')
    at('in the second cell of a wide character', 'down', 'home', 'right')
    at('below the end of the file', 'down', 'down')
    at('overstrike, below the end', alt('i'))
    at('overstrike, on the text', 'cpgup')
    at('overstrike, past the end of the line', 'end', 'right')
    at('a prompt, from virtual space', alt('g'))
    at('back from the prompt', 'esc')
    e.send(alt('i'))
    at('insert again', 'home')
    e.close()
# The cursor's color: on a block, a match and at a prompt, black on the light colors and white on the dark ones; the theme's elsewhere.
import re
def color(): return re.findall(rb'\x1b\]12;([^\x07\x1b]*)', e.output)[-1].decode()
open(d + '/f.txt', 'w').write('one two three\nfour two six\nseven two nine\n')
for theme in 'brief', 'dark', 'light', 'mono':
    for depth in '256', '16':
        e = Ed(['--no-restore', '--theme', theme, '--colors', depth, 'f.txt'], cwd=d, cols=60, rows=8); seen = [('text', color())]
        def look(label, *keys): e.send(*keys); seen.append((label, color()))
        look('block', alt('l')); look('text', 'esc'); look('prompt', 'f5'); e.type('two\r'); look('match'); look('text', 'home')
        print('%-5s %-3s' % (theme, depth), ', '.join('%s %s' % pair for pair in seen)); e.close()
# A match is seen in every kind of block.
def background(x): return e.screen.buffer[1][x].bg
for key in 'mlca':
    e = Ed(['--no-restore', 'f.txt'], cwd=d, cols=60, rows=8); e.send('f5'); e.type('two\r'); match = background(5); e.send('cpgup', alt('l')); block = background(0)
    e.send('esc', alt(key), 'down', *['right'] * 9); e.send('cf5', 'cf5', 'f5'); e.type('two\r')
    y, x = e.cursor(); row = e.screen.buffer[y]
    print(key, 'at', (y, x), 'match', row[x].bg == match, row[x + 2].bg == match, 'block before it', row[x - 1].bg == block, match != block); e.close()
print('ok cursor')

# The window commands (BRIEF's): Ctrl+T and Ctrl+B put the current line at the top or the bottom of the window, Ctrl+D and Ctrl+E
# scroll the buffer a line (the cursor stays on its line while it can), Ctrl+Home and Ctrl+End go to the top or the bottom line
# of the window in the same column, Shift+Home and Shift+End (also Alt+Home, Alt+End) to its left or right side on the same line.
open(d + '/long.txt', 'w').write(''.join('line %02d\n' % n for n in range(1, 61)))
e = Ed(['--no-restore', 'long.txt'], cwd=d, cols=40, rows=20)  # 18 text rows
def where(label, *keys):
    e.send(*keys)
    found = re.search(r'Line: (\d+)\s+Char: (\d+)', e.status())
    print('%-30s top line %s, cursor at line %s char %s, screen row %d' % (label, e.line(1).split()[1], found.group(1),
                                                                           found.group(2), e.cursor()[0]))
e.send(alt('g')); e.type('30\r'); e.send('right', 'right', 'right', 'right')
where('line 30, char 5')
where('Ctrl+T', ctrl('t'))
where('Ctrl+B', ctrl('b'))
where('Ctrl+D', ctrl('d'))
where('Ctrl+E', ctrl('e'))
where('Ctrl+Home', 'chome')
where('Ctrl+End', 'cend')
where('Shift+End', '\x1b[1;2F')
where('Shift+Home', '\x1b[1;2H')
where('Alt+End', '\x1b[1;3F')
where('Alt+Home', '\x1b[1;3H')
where('Ctrl+T on line 1', 'cpgup', ctrl('t'))
where('Ctrl+D at the top of the file', ctrl('d'))
where('Ctrl+B on line 60', 'cpgdn', ctrl('b'))
e.close()
