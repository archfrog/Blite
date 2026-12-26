from harness import *
import os, re, shlex, shutil, struct, subprocess, sys, time

# Blite reports every failed system call (Mikael's rule): one that no command can report gets an error popup with the call and its
# place in the source, and one that fails while the screen is not Blite's is written in the terminal. Calls are made to fail by
# extra/fail_calls.c, loaded with LD_PRELOAD, which a static executable (the release builds) ignores: the suite is skipped then,
# and run_suites.sh compares with expected/t_system_errors.skipped.out instead.
d = suite_folder(); os.makedirs(d)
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

# A save whose new file can't be written, closed or renamed over the old one: the error popup says so, and the old file is whole,
# with its permissions, and no temporary file is left. A failed fchmod means the permissions can't be kept: the file is written in
# place, keeping them. A backup that can't be made stops the save.
saves = d + '/saves'; os.makedirs(saves)
def failed_save(label, what, args=('--no-backups',)):
    open(saves + '/a.txt', 'w').write('old\n'); os.chmod(saves + '/a.txt', 0o640)
    e = Ed(ARGS[:2] + list(args) + ['a.txt'], cwd=saves, cols=100, rows=16, env=failing(what))
    e.type('new '); e.send(alt('w'))
    if what == 'fchmod':
        e.wait_status('Write'); shown = e.status().split('   ')[0].strip()
    else:
        shown = wait_popup(e)
    e.send('esc'); e.close()
    backup = saves + '/a.txt.bak'
    print('save, %s: %s | a.txt %r, mode %o | files: %s%s' % (label, shown, open(saves + '/a.txt').read(),
                                                           os.stat(saves + '/a.txt').st_mode & 0o777, sorted(os.listdir(saves)),
                                                           ' | a.txt.bak %r' % open(backup).read() if os.path.exists(backup) else ''))
    for name in os.listdir(saves):
        if name != 'a.txt': os.remove(saves + '/' + name)
failed_save('write fails (a full disk)', 'write=.blite-')
failed_save('close fails', 'close=.blite-')
failed_save('rename fails', 'rename=.blite-')
failed_save('fchmod fails', 'fchmod')
failed_save('the backup can\'t be written', 'write=.bak.blite-', args=('--backups',))
open(saves + '/a.txt.bak', 'w').write('earlier backup\n')
failed_save('the backup can\'t be written, with an earlier one', 'write=.bak.blite-', args=('--backups',))

# A marked block written to a file (Alt+W) on a full disk: no half file is left, and a file the user agreed to replace is whole.
for exists in False, True:
    open(saves + '/a.txt', 'w').write('one\ntwo\n')
    if exists: open(saves + '/b.txt', 'w').write('kept\n')
    e = Ed(ARGS + ['a.txt'], cwd=saves, cols=100, rows=16, env=failing('write=.blite-'))
    e.send(alt('l'), alt('w')); e.type('b.txt'); e.send('enter')
    if exists: e.send('y')
    print('block to %s file:' % ('an existing' if exists else 'a new'), wait_popup(e), '| b.txt:',
          repr(open(saves + '/b.txt').read()) if os.path.exists(saves + '/b.txt') else 'none', '| files:', sorted(os.listdir(saves)))
    e.send('esc'); e.close()
    for name in os.listdir(saves):
        if name != 'a.txt': os.remove(saves + '/' + name)

# A recovery file that can't be deleted after the save is reported (it was ignored before).
state = d + '/state'
open(saves + '/a.txt', 'w').write('old\n')
e = Ed(ARGS[:2] + ['--autosave', '1', 'a.txt'], cwd=saves, cols=100, rows=16, env=dict(failing('unlink=recovery'), XDG_STATE_HOME=state))
e.type('new '); e.pump(2.5)
recovery = lambda: [name for folder, folders, names in os.walk(state) for name in names]
print('recovery files after autosave:', len(recovery()))
e.send(alt('w')); print('unlink:', re.sub(r'a\.txt-\d+-', 'a.txt-PID-', wait_popup(e)))
e.send('enter'); e.close(); print('recovery files left:', len(recovery()))

# F10 run without a pipe or a new process: it says why. The signals' pipe fails at the start too, which the first popup shows.
for what in 'pipe', 'fork':
    e = Ed(ARGS + ['a.txt'], cwd=saves, cols=100, rows=16, env=failing(what))
    if what == 'pipe': print('pipe at the start:', wait_popup(e)); e.send('enter')
    e.send('f10'); e.type('run echo hi'); e.send('enter'); e.wait_status('Run')
    print('F10 run, %s fails:' % what, e.status().split('   ')[0].strip()); e.close()
