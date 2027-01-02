from harness import *
import os, re, shutil

# The status line and the window title.
d = suite_folder(); os.makedirs(d)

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
full = deep + '/main.c'  # /tmp/blite-XXXXXX/t_status/deep/...: as long in every run
assert title(100) == full, title(100)
assert title(100, keys=['end', 'x']) == full + '*'
assert title(36) == '/tmp/…/with/many/levels/main.c', title(36)
assert title(30) == '/tmp/…/many/levels/main.c', title(30)
assert title(26) == '/tmp/…/levels/main.c', title(26)
assert title(12) == '…/main.c', title(12)
assert title(11) == '…main.c', title(11)
assert title(9) == '…in.c', title(9)
assert title(40, args=[]) == '', title(40, args=[])  # no file
assert title(40, args=[], keys=['x']) == '*', title(40, args=[], keys=['x'])
assert title(len(full) + 4) == full, title(len(full) + 4)  # just room for the path
# One column less: the first folder after /tmp gives way.
assert title(len(full) + 3) == '/tmp/…/' + full.split("/", 3)[3], title(len(full) + 3)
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
# The syntax comes before the encoding; nothing for a file without one or with coloring off.
def status_row(args, keys=[], cols=100):
    e = Ed(['--no-backups'] + args, cwd=d, cols=cols)
    e.send(*keys)
    row = e.screen.display[-1]
    e.close()
    return row
plain = 'UTF-8  LF  RW  Line: 1  Char: 1  '
for name, syntax in {'T.md': 'Markdown  ', 'T.cs': 'C#  ', 'T.py': 'Python  ', 'T.sh': 'Shell  ', 'T.txt': ''}.items():
    open(d + '/' + name, 'w').write('x\n')
    row = status_row([name]); assert row.endswith('  ' + syntax + plain), row
row = status_row(['T.md'], [alt('i')]); assert row.endswith('  Ovr  Markdown  ' + plain), row
row = status_row(['--no-syntax-coloring', 'T.md']); assert row.endswith('  ' + plain) and 'Markdown' not in row, row
# Alt+H=Help is the first field, before Ovr too, so that it never moves; a screen too narrow for all the fields leaves it out
# first, and then the syntax (below).
row = status_row(['T.md'], ['right', alt('i')], cols=100); assert row.endswith('  Alt+H=Help  Ovr  Markdown  UTF-8  LF  RW  Line: 1  Char: 2  '), row
row = status_row(['T.md'], ['right'], cols=56); assert row == ' Alt+H=Help  Markdown  UTF-8  LF  RW  Line: 1  Char: 2  ', row
row = status_row(['T.md'], ['right'], cols=55); assert row.strip() == 'Markdown  UTF-8  LF  RW  Line: 1  Char: 2', row
# The current window's syntax; and left out, alone, when the screen is too narrow for all the fields.
row = status_row(['T.md', 'T.py'], ['f3', 'right', alt('n')]); assert 'Python' in row and 'Markdown' not in row, row
row = status_row(['T.md'], ['right'], cols=44); assert row == ' Markdown  UTF-8  LF  RW  Line: 1  Char: 2  ', row
row = status_row(['T.md'], ['right'], cols=43); assert row.strip() == 'UTF-8  LF  RW  Line: 1  Char: 2', row
print("ok status line fields")
