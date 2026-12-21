from harness import *
import os, re, shutil

# What is written to disk: trailing whitespace, line endings and empty files.
d='/tmp/t6'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)

# Trailing whitespace: always shown on a green background (every syntax, nano's default, --no-syntax-coloring); removed when saving only with --strip-trailing
# or strip_trailing = yes, and never in Markdown or diff/patch files.
def trailing_colors(name, data, args=[]):
    open(d+'/'+name,'w').write(data)
    e = Ed(['--no-backups', '--no-strip-empty-lines'] + args + [name], cwd=d)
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
    e = Ed(['--no-backups', '--no-strip-empty-lines'] + args + [name], cwd=d)
    e.send(*keys)
    e.wait_status('Write successful.')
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
assert saved('s.c', trailing, cfg='[settings]\nstrip_trailing = yes\n') == stripped
assert saved('s.mdx', trailing, cfg='[settings]\nstrip_trailing = yes\n') == trailing
assert saved('s.c', trailing, cfg='[settings]\nstrip_trailing = yes\n', args=['--no-strip-trailing']) == trailing
os.remove(d+'/.blite.cfg')
# Undo after saving brings the whitespace back into the buffer, which is then modified.
open(d+'/u.c','w').write('int x;  \n')
e = Ed(['--no-backups', '--strip-trailing', 'u.c'], cwd=d)
e.send(alt('w')); e.wait_status('Write successful.'); assert e.line(1) == 'int x;' and '*' not in e.line(0), (e.line(1), e.line(0))
e.send(alt('u')); assert e.screen.display[1].startswith('int x;  ') and 'u.c* ' in e.line(0), e.line(0)
e.close()
assert open(d+'/u.c').read() == 'int x;\n'
print("ok trailing whitespace")

# Line endings: a file with CRs and no LF has CR line ends; all kinds are written back as they were.
def line_endings(data, keys=[]):
    open(d+'/e.txt','wb').write(data)
    e = Ed(['--no-backups', '--no-strip-empty-lines', 'e.txt'], cwd=d)
    e.send(*keys)
    lines, status = [e.line(1), e.line(2)], e.status()
    e.send(alt('w'))
    e.wait_status('Write successful.')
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

# A file of one line ending keeps it when saved; an empty file, and a buffer that was emptied, are saved with no bytes.
for data in (b'\n', b'\r\n', b'\r', b'\xef\xbb\xbf\n', b'', b'\n\n', b' \t\n', b' '):
    assert saved('one.txt', data) == data, data
    assert saved('one.txt', data, keys=['x', 'bksp', alt('w')]) == data, data  # changed and changed back
assert saved('one.txt', b' \t\r\n', args=['--strip-trailing']) == b'\r\n'
assert saved('one.txt', b' ', args=['--strip-trailing']) == b''
assert saved('one.txt', b'\n', keys=['x', alt('w')]) == b'x\n'
assert saved('one.txt', b'abc\n', keys=[alt('d'), alt('w')]) == b''
e = Ed(['--no-backups', 'empty-new.txt'], cwd=d); e.send(alt('w')); e.wait_status('Write successful.'); e.close()
assert open(d+'/empty-new.txt','rb').read() == b''
print("ok single line ending")

# F10 backups on|off: the same setting as Ctrl+W (and --backups), with the same messages; a bare `backups` toggles it.
def message(): return e.status().split('   ')[0].strip()
def run(command): e.send('f10'); e.type(command); e.send('enter'); return message()
for name in ('b1.txt', 'b2.txt'): open(d + '/' + name, 'w').write('old\n')
e = Ed(['b1.txt', 'b2.txt'], cwd=d)
print(run('backups off'), '|', run('backups'), '|', run('backups off'))
e.type('x'); e.send(alt('w')); e.wait_status('Write'); print('off: .bak made:', os.path.exists(d + '/b1.txt.bak'))
e.send(ctrl('w')); print('Ctrl+W:', message())
e.send(alt('n')); e.type('y'); e.send(alt('w')); e.wait_status('Write')
print('on: .bak made:', os.path.exists(d + '/b2.txt.bak'), repr(open(d + '/b2.txt.bak').read()))
print(run('backups on'), '|', run('backups yes'))
e.send('f10'); e.type('back'); e.send('tab'); print('completed:', repr(e.status().strip()[:40])); e.send('esc'); e.close()
print("ok backups")

# F10 strip_trailing and strip_empty_lines on|off: the settings of --strip-trailing and --strip-empty-lines, for the next save;
# a bare name toggles the setting.
def save_changed(): e.type('x'); e.send('bksp', alt('w')); e.wait_status('Write')
open(d + '/st.c', 'w').write('a  \nb\n\n\n')
e = Ed(['--no-backups', '--no-strip-empty-lines', 'st.c'], cwd=d)
print(run('strip_trailing on')); print(run('strip_empty_lines')); save_changed()
print('both on:', repr(open(d + '/st.c').read())); e.close()
open(d + '/st.c', 'w').write('a  \nb\n\n\n')
e = Ed(['--no-backups', '--strip-trailing', '--strip-empty-lines', 'st.c'], cwd=d)
print(run('strip_trailing off'), '|', run('strip_empty_lines off')); save_changed()
print('both off:', repr(open(d + '/st.c').read()))
e.send('f10'); e.type('strip_e'); e.send('tab'); print('completed:', repr(e.status().strip()[:40])); e.send('esc'); e.close()
print("ok strip commands")
