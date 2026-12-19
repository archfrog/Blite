from harness import *
import os, re, shutil

# The status line and the window title.
d='/tmp/t7'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)

# The size of the marked block on the status line: characters for Alt+M and Alt+A (a line ending counts as one), lines for
# Alt+L, lines x columns for Alt+C.
open(d+'/m.txt','w').write('abcdef\nghijkl\nmnop\n')
def block_size(keys):
    e = Ed(['--no-backups','m.txt'], cwd=d)
    e.send(*keys)
    status = e.status()
    e.close()
    return status
assert ' Size: 1  Line' in block_size(['right', alt('m')])
assert ' Size: 4  Line' in block_size(['right', alt('m'), 'right', 'right', 'right'])
assert ' Size: 3  Line' in block_size(['right', alt('a'), 'right', 'right', 'right'])
assert ' Size: 6  Line' in block_size(['right', alt('a'), 'down', 'home'])
assert ' Size: 5  Line' in block_size(['right', 'right', alt('m'), 'end'])
assert ' Size: 7  Line' in block_size([alt('l')])
assert ' Size: 19  Line' in block_size([alt('l'), 'down', 'down'])
assert ' Size: 2 x 3  Line' in block_size([alt('c'), 'right', 'right', 'down'])
assert ' Size: 3 x 1  Line' in block_size(['down', 'down', alt('c'), 'up', 'up'])
assert '  Ovr  UTF-8  LF  RW  Size: 2  Line: 1  Char: 2' in block_size([alt('i'), alt('m'), 'right'])
status = block_size([alt('m'), 'right', alt('m')]); assert 'Size' not in status, status
print("ok block size")

# The window title: the file's full path and "*" if modified; folders after the first one replaced by "…" when it is too wide.
deep = d + '/deep/folder/with/many/levels'
os.makedirs(deep, exist_ok=True)
open(deep + '/main.c', 'w').write('x\n')
def title(cols, keys=[], args=['main.c'], cwd=deep):
    e = Ed(['--no-backups'] + args, cwd=cwd, cols=cols)
    e.send(*keys)
    text = e.screen.display[0].strip('═ ')
    e.close()
    return text
assert title(100) == '/tmp/t7/deep/folder/with/many/levels/main.c (C)', title(100)
assert title(100, keys=['end', 'x']) == '/tmp/t7/deep/folder/with/many/levels/main.c* (C)'
assert title(36) == '/tmp/…/with/many/levels/main.c', title(36)
assert title(30) == '/tmp/…/many/levels/main.c', title(30)
assert title(26) == '/tmp/…/levels/main.c', title(26)
assert title(12) == '…/main.c', title(12)
assert title(11) == '…main.c', title(11)
assert title(9) == '…in.c', title(9)
assert title(40, args=[]) == '', title(40, args=[])  # no file
assert title(40, args=[], keys=['x']) == '*', title(40, args=[], keys=['x'])
assert title(51) == '/tmp/t7/deep/folder/with/many/levels/main.c (C)', title(51)  # just room for the syntax
assert title(50) == '/tmp/t7/deep/folder/with/many/levels/main.c', title(50)
for name, syntax in {'T.md': ' (Markdown)', 'T.cs': ' (C#)', 'T.py': ' (Python)', 'T.sh': ' (Shell)', 'T.txt': ''}.items():
    open(d + '/' + name, 'w').write('x\n')
    assert title(100, args=[name], cwd=d) == d + '/' + name + syntax, title(100, args=[name], cwd=d)
assert title(100, args=['--no-syntax-coloring', 'T.md'], cwd=d) == d + '/T.md'  # coloring off
print("ok window title")

# The status line's fields: in a fixed order, each followed by exactly two spaces and none padded.
open(d+'/long.txt','w').write('some text here\n' * 12345)
open(d+'/latin.txt','wb').write(b'caf\xe9\r\nx\r\n')
open(d+'/bom.txt','wb').write(b'\xef\xbb\xbfabc\rdef\r')
for expected, args, keys in [
        ('UTF-8  LF  RW  Line: 1  Char: 1  ', ['long.txt'], []),
        ('UTF-8  LF  RW  Line: 12345  Char: 15  ', ['long.txt'], ['cpgdn', 'end']),
        ('Ovr  UTF-8  LF  RW  Line: 1  Char: 1  ', ['long.txt'], [alt('i')]),
        ('Rec  UTF-8  LF  RW  Line: 1  Char: 1  ', ['long.txt'], ['f7']),
        ('Ovr  Paused  UTF-8  LF  RW  Line: 1  Char: 1  ', ['long.txt'], [alt('i'), 'f7', 'sf7']),
        ('UTF-8  LF  RW  Size: 30  Line: 2  Char: 1  ', ['long.txt'], [alt('l'), 'down']),
        ('UTF-8  LF  RW  Size: 2 x 2  Line: 2  Char: 2  ', ['long.txt'], [alt('c'), 'down', 'right']),
        ('UTF-8  LF  RW  Line: 1  Char: 2  ', ['long.txt'], ['x']),
        ('Latin-1  CRLF  RO  Line: 1  Char: 1  ', ['--readonly', 'latin.txt'], []),
        ('UTF-8 BOM  CR  RW  Size: 1  Line: 1  Char: 1  ', ['bom.txt'], [alt('m')])]:
    e = Ed(['--no-backups'] + args, cwd=d)
    e.send(*keys)
    row = e.screen.display[-1]
    e.close()
    assert row.endswith('  ' + expected), (expected, row)
print("ok status line fields")
