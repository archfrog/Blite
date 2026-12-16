from harness import *
import os, re, shutil

# The .blite-session file (format version 2): what it records, what is restored, and how it copes with odd names, old and
# damaged files, and a folder it cannot write to.
d = '/tmp/t_session'
shutil.rmtree(d, ignore_errors=True)
os.makedirs(d + '/sub dir')
session = d + '/.blite-session'
open(d + '/my file.txt', 'w').write(''.join('line %d\n' % n for n in range(1, 51)))
open(d + '/sub dir/other file.c', 'w').write('a\nb\nc\nd\n')
odd = 'tab\there "quoted" back\\slash.txt'
open(d + '/' + odd, 'w').write('odd\nname\n')
open(d + '/closed.txt', 'w').write('one\ntwo\nthree\nfour\n')


def titles():
    return e.line(0)


def buffer_list():
    """The names in the buffer list (Alt+B), which is closed again."""
    e.send(alt('b'))
    names = [re.sub(r'\s+/tmp/\S.*$', '', m.group(1)).strip() for line in e.screen.display
             for m in [re.search(r'\d\)\s+(.*?)\s*║', line)] if m]
    e.send('esc')
    return names


def show_session():
    print(open(session).read().rstrip('\n'))
    print('leftover files:', sorted(n for n in os.listdir(d) if n.startswith('.blite-session.')))


# 1. Two files with spaces, a third with a tab, quotes and a backslash; a split; a bookmark; a closed file; zoom.
e = Ed(['my file.txt', 'sub dir/other file.c', odd, 'closed.txt'], cwd=d, cols=80, rows=20); e.pump(0.4)
e.send(alt('b')); e.send('end', 'enter')                 # closed.txt: move, then delete its buffer
e.send('down', 'down', 'right'); e.send('cminus')
e.send(alt('b')); e.send('home', 'enter')                # my file.txt: line 8, column 3, bookmark 3
e.send(*['down'] * 7, 'right', 'right', alt('3'))
e.send('f3', 'right')                                    # split side by side; the new window is current
e.send(alt('n'), 'down', 'down')
e.send('af2')                                            # zoom
e.send(alt('x')); print('1 exit', e.wait_exit())
show_session()

# 2. Restored: both buffers, the split with the right window current and zoomed, the bookmark.
e = Ed([], cwd=d, cols=80, rows=20); e.pump(0.5)
print('2', e.status(), '|', titles())
e.send('af2'); print('2 unzoomed:', titles())
e.send(alt('j')); e.type('3'); e.send('enter'); print('2 bookmark 3 ->', e.status()[-25:].strip())
print('2 buffers:', buffer_list())
e.send(alt('x')); e.wait_exit()

# 3. The closed file's position comes back when it is opened again.
e = Ed(['closed.txt'], cwd=d, cols=80, rows=20); e.pump(0.4)
print('3 closed.txt at', e.status()[-25:].strip())
e.send(alt('x')); e.wait_exit()

# 4. An old (version 1) session file is ignored, and replaced at exit.
open(session, 'w').write('# BRIEF Lite session\ncurrent\tmy file.txt\nbuffer\tmy file.txt\t5\t0\t0\n')
e = Ed([], cwd=d, cols=80, rows=20); e.pump(0.5)
print('4', e.status().strip()[:40], '|', titles().strip())
e.send(alt('x')); e.wait_exit()
print('4 rewritten:', open(session).read().splitlines()[3:5])

# 5. Hand-edited: CRLF, comments, blanks, unknown keys and sections; a damaged [buffer] and a missing file are skipped,
#    and a layout that does not add up falls back to one window.
open(session, 'w', newline='').write(
    '; edited by hand\r\n[session]\r\n  version   =   2  \r\ncurrent = "sub dir/other file.c"\r\nfuture = 1\r\n'
    '[buffer]\r\npath = "my file.txt"\r\nline = 12\r\n'
    '[buffer]\r\npath = "missing.txt"\r\n'
    '[buffer]\r\npath = "closed.txt"\r\nline = twelve\r\n'
    '[buffer]\r\npath = "sub dir/other file.c"\r\n'
    '[split]\r\ndirection = stacked\r\n[window]\r\npath = "my file.txt"\r\n'
    '[later-feature]\r\nx = "y"\r\n')
e = Ed([], cwd=d, cols=80, rows=20); e.pump(0.5)
print('5', e.status(), '|', titles().strip())
print('5 buffers:', buffer_list())
e.send(alt('n')); print('5 my file.txt at', e.status()[-25:].strip())
e.send(alt('x')); e.wait_exit()
print('5 sections now:', [line for line in open(session).read().splitlines() if line.startswith('[')])

# 6. A folder blite cannot write to: the old session stays as it was, and the failure is reported after exit.
before = open(session).read()
os.chmod(d, 0o555)
try:
    e = Ed([], cwd=d, cols=80, rows=20); e.pump(0.5)
    e.send(alt('x')); e.wait_exit()
    shown = ''.join(line.rstrip() for line in e.screen.display)
    message = re.search(r'blite: the session was not saved: cannot write \S+/\.blite-session\.\d+\.tmp: Permission denied', shown)
    print('6 reported:', message is not None)
finally:
    os.chmod(d, 0o755)
print('6 old session kept:', open(session).read() == before)
show_session()

# 7. Only files inside the folder tree: a session naming files outside it ("../", an absolute path, a window and a bookmark)
#    opens none of them, and a file outside opened from the command line is not recorded.
outside = '/tmp/t_session_outside'
shutil.rmtree(outside, ignore_errors=True)
os.makedirs(outside)
open(outside + '/secret.txt', 'w').write('outside\n')
open(session, 'w').write(
    '[session]\nversion = 2\ncurrent = "../t_session_outside/secret.txt"\n'
    '[buffer]\npath = "../t_session_outside/secret.txt"\n'
    '[buffer]\npath = "' + outside + '/secret.txt"\n'
    '[buffer]\npath = "my file.txt"\nline = 4\n'
    '[split]\ndirection = stacked\n'
    '[window]\npath = "' + outside + '/secret.txt"\ncurrent = yes\n'
    '[window]\npath = "my file.txt"\nline = 4\n'
    '[bookmark]\nnumber = 1\npath = "' + outside + '/secret.txt"\n'
    '[file]\npath = "sub dir/../../t_session_outside/secret.txt"\nline = 9\n')
e = Ed([], cwd=d, cols=80, rows=20); e.pump(0.5)
print('7', e.status().strip()[:30], '| windows:', [line.strip('─═ ') for line in e.screen.display if '═' in line or '──' in line][:2])
print('7 buffers:', buffer_list())
e.send(alt('j')); e.type('1'); e.send('enter'); print('7 bookmark 1 ->', e.status().strip()[:30])
e.send(alt('x')); e.wait_exit()
e = Ed([outside + '/secret.txt', 'my file.txt'], cwd=d, cols=80, rows=20); e.pump(0.4)
e.send('down', 'down')
e.send(alt('x')); e.wait_exit()
print('7 paths now:', [line for line in open(session).read().splitlines() if line.startswith(('path', 'current'))])
print('7 outside named:', 'secret' in open(session).read())
shutil.rmtree(outside, ignore_errors=True)
