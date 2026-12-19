from harness import *
import os, shutil
d='/tmp/t2'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
open(d+'/a.txt','w').write('alpha beta\n\tgamma\nlast\n')
e = Ed(['--no-backups','a.txt'], cwd=d)
# virtual space typing on 'last' line
e.send('down','down','end','right','right','right'); e.type('Z')
assert e.line(3) == 'last   Z', repr(e.line(3))
# Alt-W write
e.send(alt('w')); assert 'Write successful' in e.status(), e.status()
assert open(d+'/a.txt').read() == 'alpha beta\n\tgamma\nlast   Z\n', repr(open(d+'/a.txt').read())
# undo restores
e.send(alt('u')); assert e.line(3) == 'last', repr(e.line(3))
e.send('kp*')  # undo again (nothing more maybe)
e.send(ctrl('u')); assert e.line(3) == 'last   Z', e.line(3)
# line mark + copy + paste
e.send(ctrl('pgup') if False else 'cpgup')
e.send(alt('l'),'down','kp+'); assert 'copied' in e.status(), e.status()
e.send('cpgdn','home','ins')
e.show('after line paste')
# overstrike
e.send('cpgup', alt('i')); e.type('XY'); assert e.line(1).startswith('XYpha'), e.line(1)
e.send(alt('i'))
# Alt-D delete line
e.send(alt('d')); assert e.line(1).strip()=='gamma', e.line(1)
# column mark
e.send('cpgup')
e.close()
print("ok basic")

# The kitty keyboard protocol's "disambiguate" level, as Alacritty sends it: the keypad's keys as CSI code u, Ctrl and Alt
# combinations as CSI code;modifiers u, Esc as CSI 27 u.
open(d+'/k.txt','w').write('one\ntwo\n')
e = Ed(['--no-backups','k.txt'], cwd=d)
e.send('\x1b[57400u', '\x1b[57409u', '\x1b[57410u')  # keypad 1 . /
assert e.line(1) == '1./one', repr(e.line(1))
e.send('\x1b[57411u'); assert e.line(1) == 'one', repr(e.line(1))  # keypad * undoes the typing
e.send('\x1b[117;5u'); assert e.line(1) == '1./one', repr(e.line(1))  # Ctrl+U redoes
e.send('\x1b[57376u'); assert e.line(1) == '1./one', repr(e.line(1))  # F13: ignored, not typed
e.send('\x1b[57423u', '\x1b[57414u')  # keypad Home, Enter
assert e.line(1) == '' and e.line(2) == '1./one', (e.line(1), e.line(2))
e.send('\x1b[57419u', '\x1b[57420u', alt('l'), '\x1b[57413u')  # keypad Up, Down, Alt+L, keypad +
assert 'copied' in e.status() and 'Line: 2 ' in e.status(), e.status()
e.send(alt('l'), '\x1b[57412u'); assert e.line(2) == 'two', repr(e.line(2))  # keypad - cuts the line
e.send('\x1b[57425u'); assert e.line(2) == '1./one' and e.line(3) == 'two', (e.line(2), e.line(3))  # keypad Ins pastes
e.send('\x1b[100;3u'); assert e.line(2) == '1./one' and e.line(3) == '', (e.line(2), e.line(3))  # Alt+D deletes 'two'
e.send('\x1b[120;3u')  # Alt+X asks whether to save
assert 'save' in e.status().lower(), e.status()
e.send('\x1b[27u'); assert 'save' not in e.status().lower(), e.status()  # Esc cancels
e.close()
print("ok kitty keyboard protocol")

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

# Trailing whitespace: always shown on a green background (every syntax, nano's default, --no-syntax-coloring); removed when saving only with --strip-trailing
# or strip-trailing = yes, and never in Markdown or diff/patch files.
def trailing_colors(name, data, args=[]):
    open(d+'/'+name,'w').write(data)
    e = Ed(['--no-backups'] + args + [name], cwd=d)
    row = e.screen.buffer[1]
    colors = [row[i].bg for i in range(len(data.rstrip('\n')) + 1)]
    e.close()
    return colors
green = trailing_colors('w.c', 'int x;  \n')
assert green[6] == green[7] != green[5] == green[8], green
assert trailing_colors('w.md', 'text  \n')[4] == green[6]
assert trailing_colors('w.rb', 'x = 1\t \n')[5] == green[6]   # nano's ruby.nanorc has no such rule
assert trailing_colors('w.txt', 'text  \n')[4] == green[6]  # nano's default syntax
assert trailing_colors('w.c', 'int x;  \n', ['--no-syntax-coloring']) == green  # also with syntax coloring off
def saved(name, data, args=[], cfg=None, keys=[alt('w')]):
    if os.path.exists(d+'/.blite.cfg'):
        os.remove(d+'/.blite.cfg')
    if cfg is not None:
        open(d+'/.blite.cfg','w').write(cfg)
    open(d+'/'+name,'wb').write(data)
    e = Ed(['--no-backups'] + args + [name], cwd=d)
    e.send(*keys)
    e.close()
    return open(d+'/'+name,'rb').read()
trailing = b'int x;  \n\t\n  y = 1;\t \nz'
stripped = b'int x;\n\n  y = 1;\nz'
assert saved('s.c', trailing) == trailing
assert saved('s.c', trailing, args=['--strip-trailing']) == stripped
assert saved('s.txt', b'a \r\nb\t\r\n', args=['--strip-trailing']) == b'a\r\nb\r\n'
assert saved('s.c', b'caf\xe9  \n', args=['--strip-trailing']) == b'caf\xe9\n'  # Latin-1
assert saved('s.md', trailing, args=['--strip-trailing']) == trailing
assert saved('S.MARKDOWN', trailing, args=['--strip-trailing']) == trailing
assert saved('s.patch', b' a\n \n+b \n', args=['--strip-trailing']) == b' a\n \n+b \n'
assert saved('s.diff', b' a\n \n', args=['--strip-trailing']) == b' a\n \n'
assert saved('s.c', trailing, cfg='[settings]\nstrip-trailing = yes\n') == stripped
assert saved('s.c', trailing, cfg='[settings]\nstrip-trailing = yes\n', args=['--no-strip-trailing']) == trailing
os.remove(d+'/.blite.cfg')
# Undo after saving brings the whitespace back into the buffer, which is then modified.
open(d+'/u.c','w').write('int x;  \n')
e = Ed(['--no-backups', '--strip-trailing', 'u.c'], cwd=d)
e.send(alt('w')); assert e.line(1) == 'int x;' and '*' not in e.line(0), (e.line(1), e.line(0))
e.send(alt('u')); assert e.screen.display[1].startswith('int x;  ') and 'u.c* (C)' in e.line(0), e.line(0)
e.close()
assert open(d+'/u.c').read() == 'int x;\n'
print("ok trailing whitespace")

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
assert title(100) == '/tmp/t2/deep/folder/with/many/levels/main.c (C)', title(100)
assert title(100, keys=['end', 'x']) == '/tmp/t2/deep/folder/with/many/levels/main.c* (C)'
assert title(36) == '/tmp/…/with/many/levels/main.c', title(36)
assert title(30) == '/tmp/…/many/levels/main.c', title(30)
assert title(26) == '/tmp/…/levels/main.c', title(26)
assert title(12) == '…/main.c', title(12)
assert title(11) == '…main.c', title(11)
assert title(9) == '…in.c', title(9)
assert title(40, args=[]) == '', title(40, args=[])  # no file
assert title(40, args=[], keys=['x']) == '*', title(40, args=[], keys=['x'])
assert title(51) == '/tmp/t2/deep/folder/with/many/levels/main.c (C)', title(51)  # just room for the syntax
assert title(50) == '/tmp/t2/deep/folder/with/many/levels/main.c', title(50)
for name, syntax in {'T.md': ' (Markdown)', 'T.cs': ' (C#)', 'T.py': ' (Python)', 'T.sh': ' (Shell)', 'T.txt': ''}.items():
    open(d + '/' + name, 'w').write('x\n')
    assert title(100, args=[name], cwd=d) == d + '/' + name + syntax, title(100, args=[name], cwd=d)
assert title(100, args=['--no-syntax-coloring', 'T.md'], cwd=d) == d + '/T.md'  # coloring off
print("ok window title")

# Line endings: a file with CRs and no LF has CR line ends; all kinds are written back as they were.
def line_endings(data, keys=[]):
    open(d+'/e.txt','wb').write(data)
    e = Ed(['--no-backups','e.txt'], cwd=d)
    e.send(*keys)
    lines, status = [e.line(1), e.line(2)], e.status()
    e.send(alt('w'))
    e.close()
    return lines, status, open(d+'/e.txt','rb').read()
def f10(command): return ['\x1b[21~', command, 'enter']
lines, status, written = line_endings(b'one\rtwo\r')
assert lines == ['one', 'two'] and '  CR  RW  Line:' in status and written == b'one\rtwo\r', (lines, status, written)
assert line_endings(b'one\rtwo', keys=['X'])[2] == b'Xone\rtwo'  # no final line end
assert line_endings(b'caf\xe9\r\r', keys=['X'])[2] == b'Xcaf\xe9\r\r'  # Latin-1, an empty last line
for data in (b'one\rtwo\n', b'one\r\ntwo\r\n', b'a\rb\r\nc\r\n', b''):  # stray CRs stay characters
    lines, status, written = line_endings(data)
    assert written == data and '  CR  RW  Line:' not in status, (data, status, written)
for name, ending in (('lf', b'\n'), ('crlf', b'\r\n'), ('CR', b'\r')):
    lines, status, written = line_endings(b'one\rtwo\r', keys=f10('line_ending ' + name))
    assert 'Line endings: ' + name.upper() + '.' in status and written == b'one' + ending + b'two' + ending, (status, written)
assert line_endings(b'a\rb\r', keys=f10('crlf on'))[2] == b'a\r\nb\r\n'
assert line_endings(b'a\rb\r', keys=f10('crlf off'))[2] == b'a\nb\n'
lines, status, written = line_endings(b'a\rb\r', keys=f10('line_ending'))
assert 'Line endings: CR.' in status and '* ' not in status and written == b'a\rb\r', status  # only shown, not modified
assert 'lf, crlf or cr' in line_endings(b'a\n', keys=f10('line_ending mac'))[1]
open(d+'/cr.txt','wb').write(b'in1\rin2\r')
assert line_endings(b'x\n', keys=[alt('r'), 'cr.txt', 'enter'])[2] == b'in1\nin2\nx\n'  # Alt+R converts
print("ok line endings")

# Deleting buffers: one that is shown is replaced by the next in the buffer list (round to the first), the last one by an empty
# buffer without a file; a modified one is asked about, where the D of a held key is no answer.
import re
for n in ('1', '2', '3', '4'):
    open(d+'/b'+n,'w').write('file '+n+'\n')
def buffers():
    """The names in the open buffer list."""
    return [m.group(1) for line in e.screen.display for m in [re.search(r'\d\) [ *] (\[No file\]|\S+) ', line)] if m]
def title_of(row=0): return e.screen.display[row].strip('═─ ')
e = Ed(['--no-backups','b1','b2','b3','b4'], cwd=d)
e.send(alt('n'), alt('n'), alt('b')); assert buffers() == ['b3', 'b1', 'b2', 'b4'], buffers()  # the current one first
e.send('d'); assert buffers() == ['b1', 'b2', 'b4'], buffers()  # the shown one: the next row is shown
e.send('end', 'd'); assert buffers() == ['b1', 'b2'], buffers()  # the last row, not shown
e.send('home'); e.type('dddd'); assert buffers() == ['[No file]'], buffers()  # a held key
e.send('esc'); assert title_of() == '' and e.line(1) == '', (title_of(), e.line(1))
e.send('cminus'); assert 'No buffer to delete' in e.status(), e.status()
e.type('x'); assert title_of() == '*' and e.line(1) == 'x', title_of()  # the empty buffer is usable
e.send('cminus', 'n'); assert e.line(1) == 'x', e.line(1)
e.send('cminus', 'y'); assert title_of() == '' and e.line(1) == '', title_of()
e.close()
e = Ed(['--no-backups','b1','b2','b3'], cwd=d)
e.type('changed '); e.send(alt('b')); e.type('ddd')  # modified: asked about, however long D is held
assert 'has not been saved' in e.status(), e.status()
e.send('n'); assert buffers() == ['b1', 'b2', 'b3'], buffers()
e.send('d', 'y'); assert buffers() == ['b2', 'b3'], buffers()
e.send('esc'); assert title_of() == d+'/b2', title_of()
e.send(alt('n'), 'cminus'); assert title_of() == d+'/b2', title_of()  # Ctrl+Minus: round to the first
e.send('cminus'); assert title_of() == '' and 'Buffer deleted' in e.status(), (title_of(), e.status())  # the last one
e.close()
assert open(d+'/b1').read() == 'file 1\n'
e = Ed(['--no-backups','b1','b2','b3'], cwd=d)  # two windows: deleting the other window's buffer leaves the current one alone
e.send('f3', 'down', alt('n'))
rows = [i for i, line in enumerate(e.screen.display) if '═══' in line or '───' in line]
assert [title_of(i) for i in rows] == [d+'/b1', d+'/b2'], [title_of(i) for i in rows]
e.send(alt('b')); assert buffers() == ['b2', 'b1', 'b3'], buffers()
e.send('down', 'd', 'esc')
assert [title_of(i) for i in rows] == [d+'/b3', d+'/b2'], [title_of(i) for i in rows]
e.send(alt('b')); e.type('ddd'); e.send('esc')  # both windows end up with the empty buffer
assert [title_of(i) for i in rows] == ['', ''], [title_of(i) for i in rows]
e.send(alt('x')); assert e.wait_exit()
print("ok deleting buffers")

# Read-only buffers: no command changes the text, the modified flag or the file; moving, marking, copying and searching work.
text = 'alpha beta\n\tgamma delta\nepsilon\n'
open(d+'/ro.txt','w').write(text); open(d+'/rw.txt','w').write('other\n')
e = Ed(['--no-backups','--readonly','ro.txt','new.txt'], cwd=d)
def field(): return re.search(r' (RO|RW)\b', e.screen.display[-1]).group(1)
def unchanged(what):
    assert [e.line(i) for i in (1, 2, 3)] == ['alpha beta', '        gamma delta', 'epsilon'], (what, e.screen.display[1:5])
    assert title_of() == d+'/ro.txt', (what, title_of())
assert field() == 'RO', e.screen.display[-1]
e.send('kp+')  # copying is allowed, and fills the scrap for the paste below
for what, keys in {'typing': ['x'], 'enter': ['enter'], 'split': [ctrl('m')], 'tab': ['tab'], 'backspace': ['right', 'bksp'],
                   'delete': ['del'], 'line': [alt('d')], 'to end': [alt('k')], 'to start': [ctrl('k')], 'word': [K['abksp']],
                   'undo': [alt('u')], 'redo': [ctrl('u')], 'quote': [alt('q')], 'paste': ['ins'], 'cut': ['kp-'],
                   'pasted text': ['\x1b[200~pasted\x1b[201~'], 'translate': [alt('t')], 'read file': [alt('r')],
                   'rename': [alt('o')], 'save': [alt('w')]}.items():
    e.send('cpgup'); e.send(*keys)
    assert 'Buffer is read-only.' in e.screen.display[-1], (what, e.screen.display[-1]); unchanged(what)
for what, keys in {'block delete': ['del'], 'block cut': ['kp-'], 'indent': ['tab'], 'outdent': ['stab']}.items():
    e.send('cpgup', alt('l'), 'down', *keys)
    assert 'Buffer is read-only.' in e.screen.display[-1], (what, e.screen.display[-1]); unchanged(what)
    e.send(alt('l'))
for command in ('toupper', 'line_ending crlf', 'crlf on'):
    e.send('cpgup', 'f10'); e.type(command + '\r')
    assert 'Buffer is read-only.' in e.screen.display[-1] and '  LF  ' in e.screen.display[-1], (command, e.screen.display[-1])
    unchanged(command)
e.send('cpgup', 'f5'); e.type('gamma\r'); assert e.cursor()[0] == 2, e.cursor()  # searching works
e.send(alt('n')); assert field() == 'RW', e.screen.display[-1]  # a file that does not exist yet is to be written
e.send(alt('n'), 'cpgup', 'f10'); e.type('read_only off\r'); assert field() == 'RW', e.screen.display[-1]
e.type('x'); assert e.line(1) == 'xalpha beta', e.line(1)
e.send('f10'); e.type('read_only on\r'); assert field() == 'RW' and 'Save the buffer' in e.status(), e.status()
e.send(alt('w'), 'f10'); e.type('read_only\r'); assert field() == 'RO', e.screen.display[-1]
e.close()
assert open(d+'/ro.txt').read() == 'x' + text
os.chmod(d+'/ro.txt', 0o444)
e = Ed(['--no-backups','ro.txt','rw.txt'], cwd=d); assert field() == 'RO', e.screen.display[-1]  # the file itself
e.send(alt('n')); assert field() == 'RW', e.screen.display[-1]
e.close(); os.chmod(d+'/ro.txt', 0o644)
print("ok read-only buffers")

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

# A file of one line ending keeps it when saved; an empty file, and a buffer that was emptied, are saved with no bytes.
for data in (b'\n', b'\r\n', b'\r', b'\xef\xbb\xbf\n', b'', b'\n\n', b' \t\n', b' '):
    assert saved('one.txt', data) == data, data
    assert saved('one.txt', data, keys=['x', 'bksp', alt('w')]) == data, data  # changed and changed back
assert saved('one.txt', b' \t\r\n', args=['--strip-trailing']) == b'\r\n'
assert saved('one.txt', b' ', args=['--strip-trailing']) == b''
assert saved('one.txt', b'\n', keys=['x', alt('w')]) == b'x\n'
assert saved('one.txt', b'abc\n', keys=[alt('d'), alt('w')]) == b''
e = Ed(['--no-backups', 'empty-new.txt'], cwd=d); e.send(alt('w')); e.close()
assert open(d+'/empty-new.txt','rb').read() == b''
print("ok single line ending")
