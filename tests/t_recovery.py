from harness import *
import os, re, shutil, signal, stat, time

# Recovery files: when Blite is stopped from outside (SIGTERM, SIGHUP: the terminal is closed), the changes of modified buffers
# go to recovery files in a private folder, and the next Blite offers them back. The files themselves are never touched.
d = suite_folder(); os.makedirs(d)
state = STATE_FOLDER
folder = state + '/blite/recovery'
ARGS = ['--no-restore', '--no-backups']
def start(*names, args=ARGS, env=None):
    global e
    e = Ed(args + list(names), cwd=d, cols=100, rows=12, env=env)
def no_time(text): return re.sub(r'\d{4}-\d\d-\d\d \d\d:\d\d', 'YYYY-MM-DD HH:MM', text)  # the output must not change
def message(): return no_time(e.status().split('  ')[0].strip())
def recovery_files(): return sorted(os.listdir(folder)) if os.path.isdir(folder) else []
def stop(how=signal.SIGTERM):
    os.kill(e.pid, how); ended = e.wait_exit(5); e.close(); return ended
def popup(): return [l.strip(' ║') for l in e.screen.display if '║' in l and l.strip(' ║')]
def frame(): return [l[min(i for i in (l.find('╔'), l.find('╚')) if i >= 0):].strip() for l in e.screen.display if '╔' in l or '╚' in l]
def wait_for_question(t=5):
    """The recovery question, which is asked in a popup."""
    end = time.time() + t
    while 'Restore' not in ' '.join(popup()) and time.time() < end: e.pump(0.05)
    return no_time(' '.join(popup()))
def header(name):
    data = open(folder + '/' + name, 'rb').read(); head, text = data.split(b'\n\n', 1)
    lines = head.decode().split('\n')
    return lines[0], sorted(l.split(' = ')[0] for l in lines[1:]), text

# SIGTERM: the modified buffer goes to a recovery file, Blite ends, and the file itself is as it was.
open(d + '/a.txt', 'w').write('one\ntwo\n')
start('a.txt'); e.type('NEW '); print('ended on SIGTERM:', stop(), 'file:', repr(open(d + '/a.txt').read()))
names = recovery_files(); print('recovery files:', len(names), names[0].split('-')[0] if names else None)
first, keys, text = header(names[0]); print('header:', first, keys, 'text:', text)
print('folder private:', oct(stat.S_IMODE(os.stat(folder).st_mode)))

# The next Blite asks. n leaves it for later, and it asks again; y restores it as a modified buffer, one undo step.
start('a.txt'); print('asks:', wait_for_question()); e.send('n'); e.pump(0.3)
print('after n:', repr(e.line(1)), recovery_files() == names)
e.close()
# The popup is titled Recovery and lists its keys; Enter and typing answer nothing, and Esc is n: the file stays.
start('a.txt'); wait_for_question(); print('frame:', frame())
e.send(alt('h')); screen = '\n'.join(e.screen.display)
print('Alt+H:', 'Keys' in screen, [pair for pair in ('y restore', 'n not now', 'd delete') if re.search(pair.replace(' ', ' +', 1), screen)])
e.send('esc'); print('Esc, the question again:', 'Restore' in ' '.join(popup()), recovery_files() == names)
e.send('enter'); e.type('x'); print('Enter and x answer nothing:', 'Restore' in ' '.join(popup()), repr(e.line(1)))
e.send('esc'); e.pump(0.3); print('Esc:', popup(), repr(e.line(1)), recovery_files() == names, '| status:', repr(message()))
e.close()
start('a.txt'); wait_for_question(); e.send('y'); e.pump(0.3)
print('after y:', message(), '|', repr(e.line(1)), 'modified', 'a.txt*' in e.line(0))
e.send('kp*'); e.pump(0.2); print('undo:', repr(e.line(1)), 'modified', 'a.txt*' in e.line(0)); e.send(ctrl('u')); e.pump(0.2)
# Saving deletes the recovery file.
e.send(alt('w')); e.wait_status('Write')
print('saved:', repr(open(d + '/a.txt').read()), 'recovery files left:', recovery_files())
e.close()

# d deletes it without restoring.
start('a.txt'); e.type('X'); stop(); start('a.txt'); wait_for_question(); e.send('d'); e.pump(0.3)
print('after d:', message(), '|', repr(e.line(1)), recovery_files()); e.close()

# Two files of the same name in different folders: a recovery file records the full path, so only its own file is offered it.
for sub in ('one', 'two'):
    os.makedirs(d + '/' + sub); open(d + '/' + sub + '/TODO.md', 'w').write(sub + '\n')
start('one/TODO.md'); e.type('X'); stop()
print('same name, recovery files:', [name.split('-')[0] for name in recovery_files()])
start('two/TODO.md'); print('the other TODO.md asks nothing:', repr(wait_for_question(1)), repr(e.line(1))); e.close()
start('one/TODO.md'); print('its own TODO.md asks:', wait_for_question()); e.send('d'); e.pump(0.3)
print('after d:', repr(e.line(1)), recovery_files()); e.close()

# SIGHUP (the terminal is closed) does the same, and so does a terminal that is simply gone.
start('a.txt'); e.type('HUP '); print('ended on SIGHUP:', stop(signal.SIGHUP), len(recovery_files()))
start('a.txt'); wait_for_question(); e.send('d'); e.close()
def wait_without_terminal(t=5):
    end = time.time() + t
    while time.time() < end:
        if os.waitpid(e.pid, os.WNOHANG)[0]: return True
        time.sleep(0.05)
    return False
start('a.txt'); e.type('GONE '); os.close(e.fd); ended = wait_without_terminal()
print('ended when the terminal went away:', ended, len(recovery_files()))
e.fd = os.open('/dev/null', os.O_RDONLY)  # for close(), which no longer has a terminal to read
e.close(); start('a.txt'); wait_for_question(); e.send('d'); e.close()

# An exit the user chose deletes this Blite's recovery files, also when the changes were not saved.
start('a.txt', args=ARGS + ['--autosave', '1']); e.type('AUTO '); e.pump(1.8); print('autosave wrote:', len(recovery_files()))
e.send(alt('x')); e.pump(0.3); e.send('y'); print('exited:', e.wait_exit(3), 'recovery files:', recovery_files()); e.close()

# A recovery file of a Blite that still runs is not offered; once that Blite is gone, it is.
start('a.txt', args=ARGS + ['--autosave', '1']); e.type('ALIVE '); e.pump(1.8); first = e
start('a.txt'); e.pump(0.8); print('while the other runs:', without_version(message())); e.close()
first.close()  # killed: it can't write anything
start('a.txt'); print('after it was killed:', wait_for_question()); e.send('y'); e.pump(0.3); print(repr(e.line(1)))
e.send(alt('x')); e.pump(0.3); e.send('y'); e.wait_exit(3); e.close(); print('left:', recovery_files())

# Autosave writes only after the given time without keys, and nothing for unmodified buffers.
start('a.txt', args=ARGS + ['--autosave', '2']); e.pump(2.5); print('unmodified, after 2.5 s:', len(recovery_files()))
e.type('x'); e.pump(1.0); print('1 s after a key:', len(recovery_files()))
e.pump(1.6); print('2.6 s after it:', len(recovery_files()))
e.send('kp*'); e.pump(2.5); print('undone to the saved text:', len(recovery_files())); e.close()

# Encoding and line endings come back too.
open(d + '/l.txt', 'wb').write(b'caf\xe9\r\nline\r\n')
start('l.txt'); e.type('X'); stop(); start('l.txt'); wait_for_question(); e.send('y'); e.pump(0.3)
e.send(alt('w')); e.wait_status('Write'); print('Latin-1 CRLF restored and saved:', open(d + '/l.txt', 'rb').read()); e.close()
open(d + '/m.txt', 'wb').write(b'one\r\ntwo\nthree\r\n')                      # each line's own ending comes back
start('m.txt'); e.send('down', 'end', 'enter'); e.type('new'); stop()
start('m.txt'); wait_for_question(); e.send('y'); e.pump(0.3)
e.send(alt('w')); e.wait_status('Write'); print('mixed endings restored and saved:', open(d + '/m.txt', 'rb').read()); e.close()

# A buffer without a file: its text is offered at the next start, into a buffer of its own.
start(); e.type('no file yet'); stop(); print('unnamed:', [n.split('-')[0] for n in recovery_files()])
start(); print('asks:', wait_for_question()); e.send('y'); e.pump(0.3); print(repr(e.line(1)), '|', message())
e.send(alt('x')); e.pump(0.3); e.send('y'); e.wait_exit(3); e.close(); print('left:', recovery_files())
# One that was typed into and emptied again holds nothing to restore: no recovery file, and nothing asked at the next start.
start(); e.type('x'); e.send('bksp'); print('emptied, modified:', e.line(0).strip(' ═') == '*', end=' ')
stop(); print('| recovery files:', recovery_files())
start(); print('asks nothing:', repr(wait_for_question(1))); e.close()

# A file opened later with Alt+E is asked about then.
open(d + '/b.txt', 'w').write('bee\n'); start('b.txt'); e.type('B '); stop()
start('a.txt'); e.send(alt('e')); e.type('b.txt'); e.send('enter'); print('Alt+E asks:', wait_for_question())
e.send('y'); e.pump(0.3)
print(repr(e.line(1))); e.send(alt('x')); e.pump(0.3); e.send('y'); e.wait_exit(3); e.close()

# Deleting a modified buffer, as the user chose, deletes its recovery file.
start('b.txt', args=ARGS + ['--autosave', '1']); e.type('Z'); e.pump(1.6); n = len(recovery_files())
e.send('cminus'); e.pump(0.3); e.send('y'); e.pump(0.3); print('buffer deleted:', n, '->', len(recovery_files()))
e.close()
# In a project, the session is saved on a stop too: a plain start brings the buffers back and offers their changes.
p = d + '/project'; os.makedirs(p); open(p + '/.blite.cfg', 'w').write(''); open(p + '/c.txt', 'w').write('see\n')
e = Ed(['--no-backups', 'c.txt'], cwd=p, cols=100, rows=12); e.type('C '); stop()
e = Ed(['--no-backups'], cwd=p, cols=100, rows=12); print('project, plain start:', wait_for_question()); e.send('y'); e.pump(0.3)
print(repr(e.line(1)), 'c.txt' in e.line(0)); e.send(alt('x')); e.pump(0.3); e.send('y'); e.wait_exit(3); e.close()
# A Latin-1 buffer with characters Latin-1 can't hold is kept in UTF-8, as nothing may be lost; restored, the buffer is UTF-8.
for name in recovery_files():
    os.remove(folder + '/' + name)
open(d + '/l1.txt', 'wb').write(b'caf\xe9\n')
start('l1.txt'); e.type('\u20ac'); stop()
print('Latin-1 recovered as:', header(recovery_files()[0])[2])
start('l1.txt'); wait_for_question(); e.send('y'); e.pump(0.3); e.send('home')  # the message covers the status line's fields
print('restored:', repr(e.line(1)), 'UTF-8' in e.status(), '| file:', open(d + '/l1.txt', 'rb').read())
e.send(alt('x'), 'n'); e.close()
print('ok recovery')

# An autosave that can't write a recovery file says so in an error popup, once: later failures only on the status line, until
# a recovery file has been written again.
blocked = d + '/state-is-a-file'
open(blocked, 'w').write('')                                      # the recovery folder can't be made inside a file
open(d + '/p.txt', 'w').write('one\n')
start('p.txt', args=ARGS + ['--autosave', '1'], env={'XDG_STATE_HOME': blocked})
e.type('x'); e.pump(1.5); print('autosave failed:', popup())
e.type('typed'); e.send('esc'); print('Esc closes it:', popup(), '| typing did nothing:', e.line(1), '|', message()[:40])
e.type('y'); e.pump(1.5); print('failing again, no popup:', popup(), '|', message()[:40])
os.remove(blocked); os.makedirs(blocked)                          # now it can be written
e.type('z'); e.pump(1.5); print('written again:', popup(), '|', repr(message()[:30]))
shutil.rmtree(blocked); open(blocked, 'w').write('')              # and fails once more: the popup is back
e.type('w'); e.pump(1.5); print('failing after a success:', popup() != []); e.send('enter'); print('Enter closes it:', popup())
e.close()
os.remove(blocked)
