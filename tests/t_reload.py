from harness import *
import os, re, shutil

# Files changed by other programs: read again when the terminal's window gets the focus (ESC [ I), after Alt+Z and before saving.
# An unmodified buffer is reloaded; for a modified one the user is asked. --no-auto-reload turns it off.
d='/tmp/t10'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d + '/sub')
FOCUS, BLUR = '\x1b[I', '\x1b[O'
def write(name, text, mode='w'):
    with open(d + '/' + name, mode) as f: f.write(text)
def read(name):
    with open(d + '/' + name, newline='') as f: return f.read()
def numbered(first, last): return ''.join('line %d\n' % i for i in range(first, last + 1))
def start(args, text=None, cols=110, rows=12, cwd=d, env=None):
    global e
    if text is not None: write('a.txt', text)
    e = Ed(['--no-restore', '--no-backups'] + args, cwd=cwd, cols=cols, rows=rows, env=env)
def message(): return re.sub(r'\s{3,}.*$', '', e.status().strip())
def position(): return re.search(r'Line: \d+  Char: \d+', e.status()).group(0)
def lines(n): return [e.line(i) for i in range(1, n + 1)]

# 1. Nothing has changed, or the file was only written again: nothing happens, and the message on the status line stays.
start(['a.txt'], 'one\ntwo\n')
before = e.status()
e.send(FOCUS, BLUR, FOCUS); assert e.status() == before, e.status()
write('a.txt', 'one\ntwo\n'); e.send(FOCUS); assert e.status() == before, e.status()
assert lines(2) == ['one', 'two'], lines(2)
# 2. An unmodified buffer is reloaded. It is not modified afterwards.
e.send('right'); write('a.txt', 'one\n2\nthree\n')
e.send(FOCUS); print('2', message(), lines(3), position(), '*' in e.line(0))
# Undo takes the reload back as one step, and redo does it again.
e.send(alt('u')); print('2 undo', lines(2), '*' in e.line(0)); e.send(ctrl('u')); print('2 redo', lines(3))
e.close()

# 3. The cursor stays on its text when lines come and go above it, and a file that grows is followed.
start(['a.txt'], numbered(1, 50)); e.send(*['pgdn'] * 3); before = e.line(1), e.screen.display[e.cursor()[0]].strip(), e.cursor()
write('a.txt', 'new\nnew\n' + numbered(1, 50)); e.send(FOCUS)
print('3 inserted above', position(), (e.line(1), e.screen.display[e.cursor()[0]].strip(), e.cursor()) == before)
write('a.txt', numbered(5, 50)); e.send(FOCUS)
print('3 deleted above', position(), (e.line(1), e.screen.display[e.cursor()[0]].strip(), e.cursor()) == before)
write('a.txt', 'more\n', 'a'); e.send(FOCUS, 'cpgdn'); print('3 appended', e.status().split()[-4:], e.screen.display[e.cursor()[0]].strip())
write('a.txt', 'x\n'); e.send(FOCUS); print('3 nearly all gone', position(), lines(2))
write('a.txt', ''); e.send(FOCUS); print('3 empty', position(), lines(1), message())
write('a.txt', 'back\n'); e.send(FOCUS); print('3 back', lines(1)); e.close()

# 4. Every kind of change gives the file's text, and undo the old one, byte for byte.
texts = ['', '\n', 'a', 'a\n', 'a\nb\n', 'b\na\n', 'a\nx\nb\n', 'b\n', 'x\na\nb\n', 'a\nb\ny\n', 'a\r\nb\r\n', '\xe9 a\nb\n', 'a\n\n', 'a\na\na\n', 'a\na\n']
start(['a.txt'], texts[0])
for old in texts:
    for new in texts:
        write('a.txt', old); e.send(FOCUS, wait=0.03)
        write('a.txt', new); e.send(FOCUS, wait=0.03)
        shown = [e.line(i) for i in range(1, 5)]
        want = (new.replace('\r\n', '\n').split('\n') + [''] * 4)[:4]
        if shown != want: e.pump(0.3); shown = [e.line(i) for i in range(1, 5)]
        assert shown == want and '*' not in e.line(0), (old, new, shown, e.line(0))
e.close(); print('4 all', len(texts) ** 2, 'changes shown')
for old in ('', 'a\nb\n', 'a\nb\nc\nd\n'):
    for new in ('a\nx\nb\n', 'b\n', 'q\n', 'a\nd\n'):
        start(['a.txt'], old, rows=8); write('a.txt', new); e.send(FOCUS)
        if old != new: e.send(alt('u'))
        e.send(alt('w')); e.wait_status('Write successful.'); e.close()
        assert read('a.txt') in (old, old or '\n'), (old, new, read('a.txt'))
print('4 undone and written')

# 5. A modified buffer: "n" and Enter keep it and do not ask again; Esc asks again; "y" reloads, and undo gives the text back.
start(['a.txt'], 'one\ntwo\n'); e.type('mine '); write('a.txt', 'theirs\ntwo\n')
e.send(FOCUS); print('5', e.status().strip()); e.send('esc'); assert e.line(1) == 'mine one'
e.send(FOCUS); assert 'Reload it' in e.status(), e.status()
e.send('n'); e.send(FOCUS); assert 'Reload it' not in e.status() and e.line(1) == 'mine one', e.status()
e.send(alt('w')); e.wait_status('Write successful.'); assert read('a.txt') == 'mine one\ntwo\n'
e.type('more '); write('a.txt', 'theirs again\n'); e.send(FOCUS, 'y'); print('5 y:', message(), lines(2), '*' in e.line(0))
e.send(alt('u')); print('5 undo:', lines(2), '*' in e.line(0)); e.type('x'); e.send(alt('u')); print('5 typed and undone:', lines(1)); e.close()

# 6. Before saving: the same question; without one, an unmodified buffer is not written over the new file.
start(['a.txt'], 'one\n'); e.type('mine '); write('a.txt', 'theirs\n')
e.send(alt('w')); assert 'Reload it' in e.status(), e.status(); e.send('esc'); assert read('a.txt') == 'theirs\n'
e.send(alt('w'), 'y'); print('6 y:', message()); assert read('a.txt') == 'theirs\n' and e.line(1) == 'theirs'
e.send('home'); e.type('x'); write('a.txt', 'again\n'); e.send(alt('w'), 'n'); e.wait_status('Write successful.'); assert read('a.txt') == 'xtheirs\n'
write('a.txt', 'third\n'); e.send(alt('w')); print('6 unmodified:', message(), lines(1)); assert read('a.txt') == 'third\n'; e.close()

# 7. Several files, one of them modified, one in no window; two windows of one file.
for name in 'abc': write(name + '.txt', name + '\n')
start(['a.txt', 'b.txt', 'c.txt']); e.send(alt('n')); e.type('my '); e.send(alt('n'), 'f3', 'down')
for name in 'abc': write(name + '.txt', 'new ' + name + '\n')
e.send(FOCUS); print('7', e.status().strip()); e.send('n'); print('7', message(), e.line(1), '|', e.line(7))
e.send(alt('n')); print('7', e.line(7)); e.send(alt('n')); print('7', e.line(7)); e.close()

# 8. A deleted file is reported once, and recognized when it comes back; a new buffer takes over a file that appears.
start(['a.txt'], 'one\n'); os.remove(d + '/a.txt'); e.send(FOCUS); print('8', message(), lines(1))
e.send('right', FOCUS); assert 'no longer' not in e.status(), e.status()
write('a.txt', 'one\n'); e.send(FOCUS); assert 'reloaded' not in e.status(), e.status(); e.close()
start(['later.txt']); write('later.txt', 'here now\n'); e.send(FOCUS); print('8', message(), lines(1)); e.close()

# 9. Back from the Alt+Z shell, which has changed the file.
open(d + '/sh', 'w').write('#!/bin/sh\necho "from the shell" > a.txt\n'); os.chmod(d + '/sh', 0o755)
start(['a.txt'], 'one\n', env={'SHELL': d + '/sh'}); e.send(alt('z')); e.wait_status('reloaded'); print('9', message(), lines(1)); e.close()

# 10. Read-only buffers are reloaded too, and Latin-1, CRLF and a missing final line ending are as in the new file.
start(['--readonly', 'a.txt'], 'log 1\n'); write('a.txt', 'log 1\r\nlog 2'); e.send(FOCUS); print('10', lines(2), e.status().split()[-7:]); e.close()
start(['a.txt'], 'one\n')
with open(d + '/a.txt', 'wb') as f: f.write(b'caf\xe9\r\nx')
e.send(FOCUS); e.type('y'); e.send(alt('w')); e.wait_status('Write successful.'); print('10', open(d + '/a.txt', 'rb').read()); e.close()

# 11. Coming back while a prompt, a list or Alt+Q waits for a key does not disturb it; the file is read when it is done.
start(['a.txt'], 'one\n'); write('a.txt', 'two\n'); e.send(alt('e')); e.type('b.'); e.send(FOCUS); e.type('txt'); print('11', e.status().strip(), lines(1))
e.send('esc'); print('11', lines(1), message()); write('a.txt', 'three\n')
e.send(alt('q'), FOCUS); e.send('\t'); print('11', repr(e.screen.display[1].rstrip()), 'Reload it' in e.status()); e.close()

# 12. Turned off: by the option and in the settings file.
for args, settings in ((['--no-auto-reload'], ''), ([], '[settings]\nauto_reload = no\n'), (['--auto-reload'], '[settings]\nauto_reload = no\n')):
    write('.blite.cfg', settings); start(args + ['a.txt'], 'one\n'); write('a.txt', 'two\n'); e.send(FOCUS); print('12', args, lines(1)); e.close()
os.remove(d + '/.blite.cfg')

# 13. After F10 cd, a file opened by a relative name is still the same file; so is one behind "link/..".
start(['a.txt'], 'one\n'); e.send('f10'); e.type('cd sub'); e.send('enter'); e.type('x'); e.send(alt('w')); e.wait_status('Write successful.')
assert read('a.txt') == 'xone\n' and os.listdir(d + '/sub') == [], os.listdir(d + '/sub')
write('a.txt', 'changed\n'); e.send(FOCUS); print('13', lines(1)); e.close()
os.makedirs(d + '/far/away'); os.symlink(d + '/far/away', d + '/link'); write('far/f.txt', 'far\n')
start(['link/../f.txt']); print('13', lines(1)); e.close()

# 14. A file made read-only, or writable, by another program (chmod) changes neither its contents nor its time: the checks look at
# its permissions too. An unmodified buffer follows its file; a modified one stays RW and is told to save under another name, once;
# a buffer the user made read-only stays so; --no-auto-reload checks nothing.
def access(): return re.search(r' (RO|RW)\b', e.screen.display[-1]).group(1)
def chmod(mode): os.chmod(d + '/a.txt', mode); e.send(FOCUS)
start(['a.txt'], 'one\n')
chmod(0o444); print('14 read-only:', message(), access())
chmod(0o644); print('14 writable:', message(), access())
e.type('x'); chmod(0o444); print('14 modified:', message(), access())
e.send('left'); e.send(FOCUS); print('14 told once:', repr(message()), access())
chmod(0o644); print('14 modified, writable:', message(), access()); e.close()
for args in ['-r', 'a.txt'], ['--no-auto-reload', 'a.txt']:
    start(args, 'one\n'); before = access(); chmod(0o444); after = access(); chmod(0o644)
    print('14', ' '.join(args) + ':', before, after, access(), '| message:', repr(message())); e.close()
start(['a.txt'], 'one\n'); chmod(0o444); e.send(alt('w')); print('14 Alt+W, read-only on disk:', message()); e.close()
os.chmod(d + '/a.txt', 0o644); start(['a.txt'], 'one\n'); e.type('x'); chmod(0o444); e.send(alt('w'))
print('14 Alt+W, modified:', [l.strip(' ║') for l in e.screen.display if '║' in l and l.strip(' ║')][:2], read('a.txt') == 'one\n')
e.send('enter'); print('14 Enter asks:', message()); e.send('esc'); e.close()
os.chmod(d + '/a.txt', 0o644)
