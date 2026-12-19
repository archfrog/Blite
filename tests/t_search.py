from harness import *
import os, shutil
d='/tmp/t4'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
open(d+'/s.txt','w').write('Today, she sells sea shells by the sea shore.\nlookout cookin\nHi world, hi world\n')
e = Ed(['--no-backups','s.txt'], cwd=d)
e.send('f5'); e.type('s*e'); e.send('enter')
print(e.status(), e.cursor())
e.send('sf5'); print('again', e.cursor())
# translate with groups: {[lc]ook}{{out}|{in}} -> \1\0
e.send('cpgup','f6'); e.type('{[lc]ook}{{out}|{in}}'); e.send('enter'); e.type('\\1\\0'); e.send('enter')
e.type('g'); print(e.status())
print(e.line(2))
# \c cursor positioning & case-insensitive
e.send('cf5','cpgup','f5'); e.type('HI \\cworld'); e.send('enter'); print('cursor at', e.cursor(), e.status())
e.send('f6'); e.type('{[Hh]i} world'); e.send('enter'); e.type('\\0 there'); e.send('enter'); e.type('y'); e.type('n')
print(e.line(3), '|', e.status())
# BOL/EOL anchors and @
e.send('cf5','f6'); e.type('<{[a-z]+}'); e.send('enter'); e.type('[\\0]'); e.send('enter'); e.type('g')
e.show('after translations')
# column block: mark cols 0..3 on lines 1-3 and cut, then paste
e.send('cpgup',alt('c'),'down','down','right','right','right','kp-')
e.show('after column cut')
e.send('end','ins'); e.show('column paste at end of line 1')
e.send(alt('x')); print('exit prompt:', e.status()); e.type('n')
e.send(ctrl('x')); print('exited', e.wait_exit())
print(repr(open(d+'/s.txt').read()))

# Translate in a marked block changes nothing outside it: with a column block, only the columns, on lines of any length.
def in_block(label, text, mark, pattern, replacement, answers, key='f6', keep=False):
    """Marks with the keys `mark`, translates, and prints the text (tabs as they are saved)."""
    global e
    open(d+'/b.txt', 'w').write(text)
    e = Ed(['--no-restore', '--no-backups', 'b.txt'], cwd=d, cols=110, rows=14)
    e.send(*mark); e.send(key); e.type(pattern); e.send('enter'); e.type(replacement); e.send('enter')
    for answer in answers: e.type(answer)
    message = e.status().split('  ')[0].strip()
    if keep: return message
    e.send(alt('w')); e.wait_status('Write'); e.close()
    print('block', label + ':', repr(open(d+'/b.txt').read()), message)
aa = 'aa aa aa\n' * 4
COLUMNS = ['down', 'right', 'right', 'right', alt('c'), 'down', 'right']       # lines 2-3, the second "aa"
in_block('lines', aa, ['down', alt('l'), 'down'], 'aa', 'X', 'g')
in_block('inclusive', aa, ['down', 'right', alt('m'), 'down', 'right'], 'a', 'X', 'g')
in_block('non-inclusive', aa, ['down', 'right', alt('a'), 'down', 'right'], 'a', 'X', 'g')
in_block('columns', aa, COLUMNS, 'a', 'XYZ', 'g')
in_block('columns, backward', aa, COLUMNS, 'a', 'XYZ', 'g', key='af6')
in_block('columns, marked upward', aa, ['down', 'down', 'right', 'right', 'right', 'right', alt('c'), 'up', 'left'], 'a', 'X', 'g')
in_block('columns, one by one', aa, COLUMNS, 'a', 'X', 'nyny')
in_block('columns, backward, one by one', aa, COLUMNS, 'a', 'X', 'nyny', key='af6')
in_block('columns, only one', aa, COLUMNS, 'a', 'X', 'no')
in_block('columns, not found', 'aa bb aa\n' * 4, COLUMNS, 'aa', 'X', '')
in_block('columns, match crossing the edge', aa, COLUMNS, 'a a', 'X', '')
in_block('columns, deleting', aa, COLUMNS, 'a', '', 'g')
in_block('columns, short lines', 'aa aa aa\naaaaa\naa\n\naa aa aa\n', ['right', 'right', 'right', alt('c'), 'down', 'down', 'down', 'down', 'right'], 'a', 'X', 'g')
in_block('columns, new lines', aa, COLUMNS, 'a', 'X\\nY', 'g')
in_block('columns, new lines, backward', aa, COLUMNS, 'a', 'X\\nY', 'g', key='af6')
in_block('columns, last line', 'aa aa\naa aa', ['down', 'right', 'right', 'right', alt('c'), 'right'], 'a', 'X', 'g')
# A tab or a double-width character that is only partly inside the columns is outside.
in_block('columns, tabs', 'a\ta\ta\n' * 2, ['end', 'left', 'left', alt('c'), 'down', 'right', 'right'], '[\\ta]', 'X', 'g')
in_block('columns, wide', '漢字漢字\n' * 2, ['right', alt('c'), 'down', 'right', 'right'], '?', 'X', 'g')
# The whole translation is undone step by step, as for other translations, and the mark is gone.
message = in_block('', aa, COLUMNS, 'a', 'X', 'g', keep=True)
e.send(*[alt('u')] * 4); assert [e.line(i) for i in range(1, 5)] == ['aa aa aa'] * 4, e.text()
assert 'Size:' not in e.status(), e.status(); e.close(); print('block undo: ok')
