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
