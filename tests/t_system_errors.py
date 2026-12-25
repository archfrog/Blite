from harness import *
import os, re, shlex, shutil, struct, subprocess, sys, time

# Blite reports every failed system call (Mikael's rule): one that no command can report gets an error popup with the call and its
# place in the source, and one that fails while the screen is not Blite's is written in the terminal. Calls are made to fail by
# extra/fail_calls.c, loaded with LD_PRELOAD, which a static executable (the release builds) ignores: the suite is skipped then,
# and run_suites.sh compares with expected/t_system_errors.skipped.out instead.
d = '/tmp/t_system_errors'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
here = os.path.dirname(os.path.abspath(__file__))

def is_static(path):
    """True if the ELF file at `path` has no program interpreter (PT_INTERP), so that LD_PRELOAD can't reach it."""
    with open(path, 'rb') as f:
        data = f.read()
    is_64 = data[4] == 2
    order = '<' if data[5] == 1 else '>'
    if is_64:
        table, size, count = struct.unpack_from(order + 'Q', data, 32)[0], *struct.unpack_from(order + 'HH', data, 54)
    else:
        table, size, count = struct.unpack_from(order + 'I', data, 28)[0], *struct.unpack_from(order + 'HH', data, 42)
    return all(struct.unpack_from(order + 'I', data, table + i * size)[0] != 3 for i in range(count))

binary = shutil.which(os.environ.get('BL_BIN', 'blite'))
if is_static(binary):
    print('skipped: a static executable ignores LD_PRELOAD')
    sys.exit(0)
library = d + '/fail_calls.so'
# The compiler alone: CC can hold flags too (make passes its CC on), and a preloaded library built with the sanitizers would come
# before their runtime, which they refuse.
compiler = shlex.split(os.environ.get('CC', 'cc'))[0]
subprocess.run([compiler, '-shared', '-fPIC', '-o', library, here + '/extra/fail_calls.c', '-ldl'], check=True)

ARGS = ['--no-restore', '--no-backups', '--no-auto-reload']
# A sanitizer's runtime must come first among the libraries, which LD_PRELOAD changes: it is told not to mind.
asan = os.environ.get('ASAN_OPTIONS', '')
SANITIZER = {'ASAN_OPTIONS': (asan + ':' if asan else '') + 'verify_asan_link_order=0'}
def failing(what): return dict(SANITIZER, LD_PRELOAD=library, BLITE_FAIL=what)
def plain(text): return re.sub(r'\.c:\d+', '.c:N', text.replace(d, 'D'))
def popup_text(e): return ' '.join(' '.join(l.strip(' ║') for l in e.screen.display if '║' in l).split())
def wait_popup(e, t=10):
    end = time.time() + t
    while 'Error' not in e.text():
        assert time.time() < end, e.text(); e.pump(0.05)
    return plain(popup_text(e))
def ended(e, t=10):
    """Waits until Blite has ended; its exit status and what it wrote after leaving the screen."""
    end = time.time() + t
    while time.time() < end:
        e.pump(0.05)
        pid, status = os.waitpid(e.pid, os.WNOHANG)
        if pid:
            e.pump(0.1)
            after = e.output.decode('utf-8', 'replace').rsplit('\x1b[?1049l', 1)[-1]
            return os.waitstatus_to_exitcode(status), plain(after.replace('\r', '').strip())
    raise AssertionError('Blite did not end')

# A folder that can't be flushed after a save: the file is saved, and the popup names the call, the folder and the place.
open(d + '/a.txt', 'w').write('old\n')
e = Ed(ARGS + ['a.txt'], cwd=d, cols=100, rows=16, env=failing('fsync-folder'))
e.type('new '); e.send(alt('w'))
print('fsync:', wait_popup(e))
e.send('enter'); print('after Enter, popup gone:', 'Error' not in e.text(), '| saved:', repr(open(d + '/a.txt').read()))
e.close()

# A file that can't be closed after it was read in full: it is opened all the same (Mikael's choice), and the failure is shown.
open(d + '/read-fails.txt', 'w').write('kept text\n')
e = Ed(ARGS + ['read-fails.txt'], cwd=d, cols=100, rows=16, env=failing('fclose=read-fails'))
print('fclose:', wait_popup(e))
e.send('esc'); print('after Esc, the text:', e.line(1).strip())
e.close()

# More failures than are kept (8): those left out are counted in the last popup.
names = ['many-%02d.txt' % i for i in range(10)]
for name in names:
    open(d + '/' + name, 'w').write(name + '\n')
e = Ed(ARGS + names, cwd=d, cols=100, rows=16, env=failing('fclose=many-'))
for i in range(8):
    message = wait_popup(e)
    if i in (0, 7): print('popup %d:' % (i + 1), message)
    e.send('enter')
print('after 8 popups, no more:', 'Error' not in e.text())
e.close()

# Raw mode that can't be set at the start: Blite doesn't start, and says why in the terminal.
e = Ed(ARGS + ['a.txt'], cwd=d, cols=100, rows=16, env=failing('tcsetattr=1'))
status, text = ended(e)
print('raw mode: exit status', status, '|', text.split('\n')[-1])

# A terminal that can't be restored at the end: said in the terminal, once Blite has given the screen back.
e = Ed(ARGS + ['a.txt'], cwd=d, cols=100, rows=16, env=failing('tcsetattr=2'))
e.send(alt('x'))
status, text = ended(e)
print('restore: exit status', status, '|', text)

# Output that can't be written (a full disk): checked once at the end, so that a failed printf is never taken for success.
for option in ['--version', '--check-manual']:
    with open('/dev/full', 'w') as full:
        run = subprocess.run([binary, option], stdout=full, stderr=subprocess.PIPE, text=True)
    print(option, 'to a full disk: exit status', run.returncode, '|', run.stderr.strip())
