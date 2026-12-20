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
print('ok cursor')
