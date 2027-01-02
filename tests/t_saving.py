from harness import *
import os, re, shutil

# What is written to disk: trailing whitespace, line endings and empty files.
d = suite_folder(); os.makedirs(d)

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
    # Alt+W writes only a changed buffer: typing a letter and deleting it changes it, and leaves the text as it was.
    e.type('x'); e.send('bksp')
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
e.type('x'); e.send('bksp')  # Alt+W writes only a changed buffer
e.send(alt('w')); e.wait_status('Write successful.'); assert e.line(1) == 'int x;' and '*' not in e.line(0), (e.line(1), e.line(0))
e.send(alt('u')); assert e.screen.display[1].startswith('int x;  ') and 'u.c* ' in e.line(0), e.line(0)
e.close()
assert open(d+'/u.c').read() == 'int x;\n'
print("ok trailing whitespace")

# Line endings: CR, LF and CR LF all end a line, and every line is written back with its own ending.
def line_endings(data, keys=[]):
    open(d+'/e.txt','wb').write(data)
    e = Ed(['--no-backups', '--no-strip-empty-lines', 'e.txt'], cwd=d)
    e.send(*keys)
    lines, status = [e.line(1), e.line(2)], e.status()
    e.type('x'); e.send('bksp')  # Alt+W writes only a changed buffer
    e.send(alt('w'))
    e.wait_status('Write successful.')
    e.close()
    return lines, status, open(d+'/e.txt','rb').read()
def f10(command): return ['\x1b[21~', command, 'enter']
lines, status, written = line_endings(b'one\rtwo\r')
assert lines == ['one', 'two'] and '  CR  RW  Line:' in status and written == b'one\rtwo\r', (lines, status, written)
assert line_endings(b'one\rtwo', keys=['X'])[2] == b'Xone\rtwo'  # no final line end
assert line_endings(b'caf\xe9\r\r', keys=['X'])[2] == b'Xcaf\xe9\r\r'  # Latin-1, an empty last line
for data in (b'one\rtwo\n', b'one\r\ntwo\r\n', b'a\rb\r\nc\r\n', b''):  # mixed endings are written back unchanged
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
open(d+'/cr.txt','wb').write(b'in1\rin2\nin3\r\n')                                  # all three end a line there too
assert line_endings(b'x\n', keys=[alt('r'), 'cr.txt', 'enter'])[2] == b'in1\nin2\nin3\nx\n'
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

# A file of zero bytes, with the default settings: saved unchanged it stays zero bytes, and only what is typed changes it.
def zero_bytes(*keys):
    open(d + '/zero.txt', 'wb').write(b'')
    e = Ed(['--no-backups', 'zero.txt'], cwd=d); e.type('x'); e.send('bksp', *keys, alt('w')); e.wait_status('Write'); e.close()
    return open(d + '/zero.txt', 'rb').read()
print('zero bytes, saved:', zero_bytes(), '| typed:', zero_bytes('x'), '| two lines:', zero_bytes('a', 'enter', 'b'),
      '| undone:', zero_bytes('a', 'enter', 'b', 'kp*', 'kp*', 'kp*'), '| below the end:', zero_bytes('down', 'down', 'x'))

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

# A Latin-1 file never gets characters it can't hold written as something else (2.2.0 wrote them as ?): saving asks whether to
# save as UTF-8, and N saves nothing; Latin-1 text alone is still saved as Latin-1, without asking. Writing a block asks too.
def latin1_buffer(data=b'caf\xe9\n'):
    global e
    open(d + '/l1.txt', 'wb').write(data)
    e = Ed(['--no-backups', 'l1.txt'], cwd=d)
def file_bytes(name='l1.txt'): return open(d + '/' + name, 'rb').read() if os.path.exists(d + '/' + name) else None
def encoding(): return [f for f in ('Latin-1', 'UTF-8') if f in e.status()]
latin1_buffer(); e.type('\u00e5'); e.send(alt('w')); e.wait_status('Write')
print('Latin-1 alone:', file_bytes(), encoding()); e.close()
latin1_buffer(); e.type('\u20ac'); e.send(alt('w')); print('asks:', e.status().strip())
e.send('n'); print('n:', e.status().strip()[:12], file_bytes(), encoding(), '| modified:', 'l1.txt*' in e.screen.display[0])
e.send(alt('w'), 'esc'); print('Esc:', e.status().strip()[:12], file_bytes())
e.send(alt('w')); e.send('y'); e.wait_status('Write')
print('y:', e.status().strip()[:16], file_bytes(), encoding()); e.close()
latin1_buffer(b'one\ncaf\xe9\n'); e.send('down', 'end'); e.type('\u20ac'); e.send('up', alt('l'), 'down', alt('w'))
e.type('block.txt'); e.send('enter'); print('block asks:', e.status().strip())
e.send('n'); print('block n:', e.status().strip()[:12], file_bytes('block.txt'))
e.send(alt('l'), 'up', alt('l'), 'down', alt('w')); e.type('block.txt'); e.send('enter', 'y'); e.wait_status('Write')
print('block y:', file_bytes('block.txt'), '| buffer still', encoding(), file_bytes()); e.close()
print("ok Latin-1")

# Mixed line endings: every line keeps its own, so saving writes the file back unchanged, and opening it says how many lines end
# in each way (from the command line and with Alt+E). One kind alone, or a last line without an ending, says nothing.
def mixed(data, keys=[]):
    open(d + '/m.txt', 'wb').write(data)
    e = Ed(['--no-backups', '--no-strip-empty-lines', 'm.txt'], cwd=d)
    shown = e.status().split('  ')[0].strip()
    shown = shown if shown.startswith('Mixed') else '-'
    e.send(*keys); e.type('x'); e.send('bksp', alt('w')); e.wait_status('Write'); e.close()
    return shown, open(d + '/m.txt', 'rb').read()
print('mostly CRLF:', *mixed(b'a\r\nb\nc\r\n'))
print('one LF in four:', *mixed(b'a\r\nb\nc\r\nd\r\n'))
print('mostly LF:', *mixed(b'a\nb\r\nc\n'))
print('CRLF only:', *mixed(b'a\r\nb\r\n'))
print('last line without ending:', *mixed(b'a\r\nb\r\nc'))
open(d + '/m.txt', 'wb').write(b'a\r\nb\nc\r\nd\n')
e = Ed(['--no-backups'], cwd=d); e.send(alt('e')); e.type('m.txt'); e.send('enter'); print('Alt+E:', e.status().strip()); e.close()
print("ok mixed line endings")

# Each line keeps its own line ending, and saving writes them all as they were. A new line gets the ending of the line it is made
# from; joined lines keep the lower one's, except that removing the last lines leaves the line above with its own. Undo brings
# every ending back, F10 line_ending converts them all as one undo step, and a reload sees a change in the endings alone.
M = b'a\r\nb\nc\r\n'
def endings(data, *keys, name='p.txt'):
    open(d + '/' + name, 'wb').write(data)
    e = Ed(['--no-backups', '--no-strip-empty-lines', '--no-clipboard', name], cwd=d, cols=140)  # the fields after a message
    e.send(*keys); fields = re.findall(r'\b(LF|CRLF|CR|MIXED)\b', e.status())
    # Alt+W writes only a changed buffer: a letter typed at the start of the file and deleted changes it, and not its text.
    e.send('esc', 'cpgup'); e.type('x'); e.send('bksp', alt('w')); e.wait_status('Write successful.'); e.close()
    return (fields[-1] if fields else '?'), open(d + '/' + name, 'rb').read()
kept = [M, b'a\r\nb\nc\rd\r\n', b'a\rb\rc\r', b'a\r\r\nb\n\rc', b'\r\n\r\n\r', b'a\nb\r\n\r\n', b'a\r\nb', b'a\r\nb\r\n', b'']
for data in kept:
    field, saved_data = endings(data); print('kept %r:' % data, field); assert saved_data == data, (data, saved_data)
cases = [('Enter on an LF line', ['down', 'end', 'enter', 'x'], b'a\r\nb\nx\nc\r\n'),
         ('Enter on a CRLF line', ['end', 'enter', 'x'], b'a\r\nx\r\nb\nc\r\n'),
         ('Enter and undo', ['down', 'end', 'enter', alt('u')], M),
         ('joining', ['end', 'del'], b'ab\nc\r\n'),
         ('joining and undo', ['end', 'del', alt('u')], M),
         ('cutting the last line', ['down', 'down', 'kp-'], b'a\r\nb\n'),
         ('cutting and undo', ['down', 'down', 'kp-', alt('u')], M),
         ('pasting a CRLF line before an LF one', ['kp+', 'down', 'ins'], b'a\r\na\nb\nc\r\n'),
         ('line_ending lf', f10('line_ending lf'), b'a\nb\nc\n'),
         ('line_ending lf and undo', f10('line_ending lf') + [alt('u')], M),
         ('line_ending lf, undo, redo', f10('line_ending lf') + [alt('u'), ctrl('u')], b'a\nb\nc\n')]
for name, keys, expected in cases:                                            # send() types what is not a key's name
    field, saved_data = endings(M, *keys); print(name + ':', field, saved_data); assert saved_data == expected, (name, saved_data)
# CR LF, LF and CR all end a line, wherever they are: a lone CR in a file with LFs too.
open(d + '/p.txt', 'wb').write(b'one\rtwo\nthree\r\r\nfour'); e = Ed(['--no-backups', 'p.txt'], cwd=d)
print('three kinds:', [e.line(i) for i in range(1, 6)], e.status().split('  ')[0].strip()); e.close()
# The file's own line ending, for a last line without one, is the one most lines have; a tie goes to LF, then CRLF.
ties = [(b'a\r\nb\nc', b'a\r\nb\nc\nx'), (b'a\r\nb\rc', b'a\r\nb\rc\r\nx'), (b'a\nb\r\nc\r\nd', b'a\nb\r\nc\r\nd\r\nx')]
for data, expected in ties:
    field, saved_data = endings(data, 'cpgdn', 'end', 'enter', 'x'); print('tie %r:' % data, saved_data)
    assert saved_data == expected, (data, saved_data)
# Alt+W writes a block's lines with their own endings (to a new file: one that exists is replaced only after a question).
open(d + '/p.txt', 'wb').write(M); e = Ed(['--no-backups', 'p.txt'], cwd=d)
if os.path.exists(d + '/w.txt'): os.remove(d + '/w.txt')
e.send(alt('l'), 'down', alt('w')); e.type('w.txt'); e.send('enter'); e.wait_status('Write successful.'); e.close()
assert open(d + '/w.txt', 'rb').read() == b'a\r\nb\n', open(d + '/w.txt', 'rb').read()
# A reload that changes only the line endings, and back.
open(d + '/p.txt', 'wb').write(M); e = Ed(['--no-backups', 'p.txt'], cwd=d, cols=130); assert 'MIXED' in e.status(), e.status()
open(d + '/p.txt', 'wb').write(b'a\nb\nc\n'); e.send('\x1b[I'); e.wait_status('LF')
print('reloaded as LF:', 'MIXED' not in e.status())
open(d + '/p.txt', 'wb').write(M); e.send('\x1b[O', '\x1b[I'); e.wait_status('MIXED'); e.type('x'); e.send('bksp', alt('w'))
e.wait_status('Write successful.'); e.close(); assert open(d + '/p.txt', 'rb').read() == M, open(d + '/p.txt', 'rb').read()
print('ok per-line endings')

# A save that fails is shown in an error popup, which only Enter and Esc close. Enter asks for another name and saves the buffer
# under it, as BRIEF did; Esc, or no new name, leaves it modified. Alt+X with w doesn't exit when a save fails. A block that
# can't be written gets the popup too.
locked = d + '/locked'
def locked_buffer(*keys):
    os.makedirs(locked, exist_ok=True); os.chmod(locked, 0o755); open(locked + '/f.txt', 'w').write('one\n')
    global e
    e = Ed(['--no-backups', '--no-restore', '--no-clipboard', 'locked/f.txt'], cwd=d, cols=80, rows=14)
    e.type('x')  # modified first: a buffer that isn't would become read-only when the file does (READ-ONLY-CHANGES)
    os.chmod(locked + '/f.txt', 0o444); os.chmod(locked, 0o555)              # neither the file nor its folder takes a write
    e.wait_status('now read-only on disk')  # the watcher's message, so that it can't come in the middle of what follows
    e.send(*keys)
def unlock(): os.chmod(locked, 0o755); os.chmod(locked + '/f.txt', 0o644)
def popup(): return [l.strip() for l in e.screen.display if '║' in l or 'Error' in l or 'Esc' in l]
for name in ('another.txt', 'kept.txt'):
    if os.path.exists(d + '/' + name): os.remove(d + '/' + name)
locked_buffer(alt('w')); print('failed save:', popup())
e.type('abc'); e.send('bksp', 'f5', 'del'); print('other keys do nothing:', e.line(1), popup() != [])
e.send('enter'); print('Enter asks:', e.status().strip()[:40])
e.send(*['bksp'] * 12); e.type('../another.txt'); e.send('enter'); print('saved under it:', e.status().strip()[:17])
e.close(); unlock(); print('another.txt:', repr(open(d + '/another.txt').read()), '| f.txt:', repr(open(locked + '/f.txt').read()))
locked_buffer(alt('w'), 'esc'); print('Esc:', popup(), e.status().strip()[:40], '| modified:', '*' in e.screen.display[0])
e.close(); unlock()
locked_buffer(alt('w'), 'enter', 'esc'); print('Enter, then no name:', popup(), '| modified:', '*' in e.screen.display[0])
e.close(); unlock()
locked_buffer(alt('w'), 'enter', 'enter'); print('the same name again: the popup is back:', popup() != [])
e.send('esc'); print('  Esc:', popup(), '| modified:', '*' in e.screen.display[0]); e.close(); unlock()
locked_buffer(alt('x'), 'w'); print('Alt+X w:', popup() != []); e.send('esc')
print('  still running:', not e.wait_exit(0.5), '| modified:', '*' in e.screen.display[0]); e.close(); unlock()
locked_buffer(alt('x'), 'w', 'enter'); e.send(*['bksp'] * 12); e.type('../kept.txt'); e.send('enter')
exited = e.wait_exit(3); kept = repr(open(d + '/kept.txt').read()) if os.path.exists(d + '/kept.txt') else None
print('Alt+X w, another name: exited:', exited, '| kept.txt:', kept)
e.close(); unlock()
locked_buffer('home', alt('l'), alt('w')); e.type('b.txt'); e.send('enter'); print('block:', popup()); e.send('enter')
print('  closed:', popup()); e.close(); unlock()
print('ok error popups')

# Alt+W in a buffer without a file asks "Write as:": a name saves there and the syntax follows it; Esc and an empty answer save
# nothing; `~` is the home folder (a test one). An existing file is replaced only after y; a file open in another buffer is
# refused, as by Alt+O; a folder that doesn't exist gives the error popup. Writing a block over an existing file asks too.
os.makedirs(d + '/unnamed'); u = d + '/unnamed'
def unnamed_buffer(*args):
    global e
    e = Ed(['--no-backups', '--no-restore'] + list(args), cwd=u, env={'HOME': u}); e.type('int x;')
def message(): return e.status().split('   ')[0].strip()
def popup_text(): return ' '.join(' '.join(l.strip(' ║') for l in e.screen.display if '║' in l).split())
unnamed_buffer(); e.send(alt('w')); print('unnamed, Alt+W:', repr(message()))
e.type('new.c'); e.send('enter'); e.wait_status('Write')
print('  new.c:', repr(message()), '| syntax:', 'C  UTF-8' in e.status(), '| title:', e.line(0).strip(' ─═').split('/')[-1],
      '|', repr(open(u + '/new.c').read())); e.close()
for answer in ['esc'], [ctrl('u'), 'enter']:
    unnamed_buffer(); e.send(alt('w')); e.send(*answer)
    print('  %s:' % ('Esc' if answer == ['esc'] else 'empty'), repr(message()), '| modified:', e.line(0).strip(' ─═'), '| files:', sorted(os.listdir(u)))
    e.close()
unnamed_buffer(); e.send(alt('w')); e.type('~/home.c'); e.send('enter'); e.wait_status('Write')
print('  ~/home.c:', repr(message()), os.path.exists(u + '/home.c')); e.close()
open(u + '/old.txt', 'w').write('precious\n')
for key in 'n', 'esc', 'y':
    unnamed_buffer(); e.send(alt('w')); e.type('old.txt'); e.send('enter'); question = message(); e.send(key)
    print('  old.txt, %s:' % key, repr(question), '->', repr(message()), '| old.txt:', repr(open(u + '/old.txt').read())); e.close()
    open(u + '/old.txt', 'w').write('precious\n')
unnamed_buffer(); e.send(alt('e')); e.type('old.txt'); e.send('enter', alt('n'))  # back to the buffer without a file
e.send(alt('w')); e.type('old.txt'); e.send('enter')
print('  another buffer\'s file:', repr(message()), '| old.txt:', repr(open(u + '/old.txt').read())); e.close()
unnamed_buffer(); e.send(alt('w')); e.type('no/such/x.c'); e.send('enter'); e.pump(0.3)
print('  missing folder:', repr(popup_text()[:70])); e.send('esc'); e.close()
for key in 'n', 'y':
    open(u + '/block.txt', 'w').write('kept\n')
    e = Ed(['--no-backups', '--no-restore', 'old.txt'], cwd=u); e.send(alt('l'), alt('w')); e.type('block.txt'); e.send('enter')
    question = message(); e.send(key)
    print('block over block.txt, %s:' % key, repr(question), '->', repr(message()), '|', repr(open(u + '/block.txt').read())); e.close()
print("ok writing a buffer without a file")

# Alt+W writes only a changed buffer, as BRIEF: an unchanged one says "File has not been modified -- not written." and leaves the
# file as it is, also after undo back to the text as it was saved; the buffer list's Alt+W says "Buffer not modified.". A buffer
# whose file is gone from the disk is written back, and one without a file still asks for a name (above).
os.makedirs(d + '/unchanged'); c = d + '/unchanged'
open(c + '/u.txt', 'w').write('one  \n\n\n')
os.utime(c + '/u.txt', (1_000_000_000, 1_000_000_000))
def unchanged(): return os.stat(c + '/u.txt').st_mtime == 1_000_000_000 and open(c + '/u.txt').read() == 'one  \n\n\n'
e = Ed(['--no-backups', '--no-restore', '--strip-trailing', 'u.txt'], cwd=c)
e.send(alt('w')); e.wait_status('not written'); print('unchanged, Alt+W:', repr(message()), '| file untouched:', unchanged())
e.type('x'); e.send(alt('u')); e.send(alt('w')); e.wait_status('not written')
print('  typed and undone:', repr(message()), '| file untouched:', unchanged())
e.send(alt('b')); e.send(alt('w')); e.send('esc')  # the list shows its keys on the status line, and the message when it closes
e.wait_status('not modified'); print('  buffer list, Alt+W:', repr(message()), unchanged())
os.remove(c + '/u.txt'); e.wait_status('no longer exists')
e.send(alt('w')); e.wait_status('Write successful.'); print('  deleted on disk, Alt+W:', repr(message()),
                                                          repr(open(c + '/u.txt').read()))
e.close()
print('ok Alt+W writes only a changed buffer')
