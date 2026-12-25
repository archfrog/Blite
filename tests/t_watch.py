from harness import *
import os, re, shutil, subprocess, time

# Files changed by other programs while Blite waits for input: seen at once, without a focus report (see t_reload for the rest).
d='/tmp/t11'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d + '/sub'); os.makedirs(d + '/real')
def write(name, text, mode='w'):
    with open(d + '/' + name, mode) as f: f.write(text)
def start(args, text=None, options=[], rows=10):
    global e
    if text is not None: write('a.txt', text)
    e = Ed(['--no-restore', '--no-backups'] + options + args, cwd=d, cols=100, rows=rows)
def message(): return re.sub(r'\s{3,}.*$', '', e.status().strip())
def wait_line(text, n=1, seconds=4):
    end = time.time() + seconds
    while e.line(n) != text and time.time() < end: e.pump(0.05)
    assert e.line(n) == text, (text, e.line(n), e.status())
def cpu_ticks():
    fields = open('/proc/%d/stat' % e.pid).read().rsplit(')', 1)[1].split()
    return int(fields[11]) + int(fields[12])

# 1. Every way to write a file: in place, by replacing it, by deleting and creating it; and undo takes it back.
start(['a.txt'], 'one\n')
write('a.txt', 'two\n'); wait_line('two'); print('1', message(), '*' in e.line(0))
write('new', 'three\n'); os.rename(d + '/new', d + '/a.txt'); wait_line('three')
os.remove(d + '/a.txt'); write('a.txt', 'four\n'); wait_line('four')
write('more', 'five\n'); shutil.copy(d + '/more', d + '/a.txt'); wait_line('five')
e.send(alt('u')); assert e.line(1) == 'four', e.line(1)
e.close()
# 1b. A file made read-only, and writable again (chmod), is noticed without a focus report too.
start(['a.txt'], 'one\n'); os.chmod(d + '/a.txt', 0o444); e.wait_status('read-only on disk'); print('1b', message())
os.chmod(d + '/a.txt', 0o644); e.wait_status('written again'); print('1b', message()); e.close()
# 2. A deleted file is reported; a file that Blite saves itself is not "changed".
start(['a.txt'], 'one\n'); os.remove(d + '/a.txt'); e.wait_status('no longer exists'); print('2', message(), e.line(1))
e.type('x'); e.send(alt('w')); e.wait_status('Write successful.'); e.pump(0.5); print('2', message()); e.close()
# 3. A modified buffer: told once, without a question, so typing goes on; saving asks.
start(['a.txt'], 'one\n'); e.type('my '); write('a.txt', 'theirs\n'); e.wait_status('changed on disk'); print('3', message())
e.type('yn'); assert e.line(1) == 'my ynone', e.line(1)
write('other', 'x'); e.pump(0.3); assert 'changed' not in e.status(), e.status()
e.send(alt('w')); print('3', e.status().strip()); e.send('y'); assert e.line(1) == 'theirs'; e.close()
# 4. Written slowly, with pauses shorter than the 100 ms Blite waits for: not read half finished. The pauses are measured from
#    one change of the file to the next (opening it empties it, the first change), as a busy machine may make one longer; then
#    Blite may read the file in between, as it should.
start(['a.txt'], 'one\n'); seen = set(); longest = 0
with open(d + '/a.txt', 'w') as f:
    changed = time.time()
    for i in range(8):
        e.pump(0.03); seen.add((e.line(1), e.line(8)))
        f.write('part %d\n' % i); f.flush(); now = time.time(); longest = max(longest, now - changed); changed = now
wait_line('part 7', 8); assert longest > 0.08 or seen == {('one', '')}, (seen, longest); e.close()
# 5. A file written to all the time is still shown along the way, and other files in the folder do not matter.
start(['a.txt'], 'log\n'); seen = set(); end = time.time() + 2.5; i = 0
while time.time() < end:
    i += 1; write('a.txt', 'entry %d\n' % i, 'a'); write('noise', 'x'); e.pump(0.02); seen.add(e.line(2))
print('5', seen == {'', 'entry 1'})
end = time.time() + 5; e.send('cpgdn')  # after reading a file, Blite leaves it alone for nine times as long as that took
while 'Line: %d ' % (i + 1) not in e.status() and time.time() < end: e.pump(0.05); e.send('cpgdn')
assert 'Line: %d ' % (i + 1) in e.status(), (i, e.status()); e.close()
# 6. A buffer opened later, one in another folder, one in no window, and one no longer open.
start(['a.txt'], 'one\n'); write('sub/b.txt', 'b\n'); e.send(alt('e')); e.type('sub/b.txt'); e.send('enter')
write('sub/b.txt', 'new b\n'); wait_line('new b'); write('a.txt', 'new a\n'); e.wait_status('a.txt has changed'); print('6', message())
e.send(alt('n')); assert e.line(1) == 'new a', e.line(1); e.close()
# 7. Through a link to a file in another folder.
write('real/c.txt', 'c\n'); os.symlink(d + '/real/c.txt', d + '/link.txt')
start(['link.txt']); write('real/c.txt', 'new c\n'); wait_line('new c'); e.close()
# 8. The folder is deleted and created again.
start(['sub/b.txt']); shutil.rmtree(d + '/sub'); e.wait_status('no longer exists'); print('8', message()); os.makedirs(d + '/sub'); write('sub/b.txt', 'back\n')
e.send('\x1b[I'); wait_line('back'); write('sub/b.txt', 'again\n'); wait_line('again'); e.close()
# 9. While a prompt waits, what is typed there stays; the file is read afterwards.
start(['a.txt'], 'one\n'); e.send(alt('e')); e.type('su'); write('a.txt', 'two\n'); e.pump(0.4); e.type('b'); print('9', e.status().strip()); e.send('esc'); wait_line('two'); e.close()
# 10. Keys typed while files change all arrive, also keys that are escape sequences.
start(['a.txt', 'x.txt'], 'a\n'); e.send(alt('n'))
for i in range(40): write('a.txt', '%d\n' % i); e.send('z', wait=0.01); e.send('left', wait=0.01); e.send('end', wait=0.01)
e.pump(0.5); assert e.line(1) == 'z' * 40, e.line(1); e.close()
# 11. Turned off; and no time is used while nothing happens.
start(['a.txt'], 'one\n', ['--no-auto-reload']); write('a.txt', 'two\n'); e.pump(0.5); assert e.line(1) == 'one'; e.close()
start(['a.txt'], 'one\n'); write('a.txt', 'two\n'); wait_line('two'); before = cpu_ticks(); e.pump(1.5); print('11 idle:', cpu_ticks() - before <= 1); e.close()
# 12. The shell does not inherit the watch.
write('sh', '#!/bin/sh\nls -l /proc/$$/fd | grep -c inotify > %s/count\n' % d); os.chmod(d + '/sh', 0o755); os.environ['SHELL'] = d + '/sh'
def count():
    try: return open(d + '/count').read().strip()
    except FileNotFoundError: return ''
start(['a.txt']); e.send(alt('z')); end = time.time() + 10
while count() == '' and time.time() < end: e.pump(0.05)  # the shell may be slow to start on a busy machine
print('12', count()); e.close()
# 13. F10 auto_reload: off, on again (which reads what has changed meanwhile), and a bare name toggles it.
def run(command): e.send('f10'); e.type(command); e.send('enter')
start(['a.txt'], 'one\n'); run('auto_reload off'); print('13', message())
write('a.txt', 'two\n'); e.pump(0.5); assert e.line(1) == 'one', e.line(1)
run('auto_reload on'); print('13', message()); assert e.line(1) == 'two', e.line(1); write('a.txt', 'three\n'); wait_line('three')
run('auto_reload'); print('13', message()); run('auto_reload'); print('13', message())
run('auto_reload off'); e.type('my '); write('a.txt', 'theirs\n'); e.pump(0.4); run('auto_reload on'); print('13', message()); e.close()
