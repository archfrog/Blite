from harness import *
import os, re, shutil

# The session in the project file .blite.cfg (format version 2): what it records, what is restored, and how it copes with odd
# names, old and damaged files, a folder it cannot write to, and where blite looks for the file.
d = suite_folder()
os.makedirs(d + '/sub dir')
session = d + '/.blite.cfg'
open(session, 'w').close()                               # the user asks for a session by creating an empty file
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
    # The path follows the name: /tmp/..., or …/... when the list shortens a path too wide for it.
    names = [re.sub(r'\s+(/tmp/|…/)\S.*$', '', m.group(1)).strip() for line in e.screen.display
             for m in [re.search(r'\d\)\s+(.*?)\s*║', line)] if m]
    e.send('esc')
    return names


def show_session():
    print(open(session).read().rstrip('\n'))
    print('leftover files:', sorted(n for n in os.listdir(d) if n.startswith('.blite.cfg.')))


# 1. Two files with spaces, a third with a tab, quotes and a backslash; a split; a bookmark; a closed file; zoom.
e = Ed(['my file.txt', 'sub dir/other file.c', odd, 'closed.txt'], cwd=d, cols=80, rows=20)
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
e = Ed([], cwd=d, cols=80, rows=20)
print('2', e.status(), '|', titles())
e.send('af2'); print('2 unzoomed:', titles())
e.send(alt('j')); e.type('3'); e.send('enter'); print('2 bookmark 3 ->', e.status()[-25:].strip())
print('2 buffers:', buffer_list())
e.send(alt('x')); e.wait_exit()

# 3. A closed file is forgotten, so it opens at the top; named on the command line it is added to the restored session.
e = Ed(['closed.txt'], cwd=d, cols=80, rows=20)
print('3 closed.txt at', e.status()[-25:].strip(), '| buffers:', buffer_list())
e.send(alt('x')); e.wait_exit()

# 4. A session of another version is ignored, and replaced at exit; blite 1.6's .blite-session is neither read nor touched.
old_session = '# Blite session\ncurrent\tmy file.txt\nbuffer\tmy file.txt\t5\t0\t0\n'
open(d + '/.blite-session', 'w').write(old_session)
open(session, 'w').write('[session]\nversion = 1\ncurrent = "my file.txt"\n[buffer]\npath = "my file.txt"\nline = 5\n')
e = Ed([], cwd=d, cols=80, rows=20)
print('4', without_version(e.status().strip())[:40], '|', titles().strip())
e.send(alt('x')); e.wait_exit()
print('4 rewritten:', [line for line in open(session).read().splitlines() if not line.startswith('#')][:3])
print('4 .blite-session untouched:', open(d + '/.blite-session').read() == old_session)
os.remove(d + '/.blite-session')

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
e = Ed([], cwd=d, cols=80, rows=20)
print('5', e.status(), '|', titles().strip())
print('5 buffers:', buffer_list())
e.send(alt('n')); print('5 my file.txt at', e.status()[-25:].strip())
e.send(alt('x')); e.wait_exit()
print('5 sections now:', [line for line in open(session).read().splitlines() if line.startswith('[')])

# 6. A project file the user cannot write: the old session stays as it was, and the failure is reported after exit.
before = open(session).read()
os.chmod(session, 0o444)
try:
    e = Ed([], cwd=d, cols=80, rows=20)
    e.send(alt('x')); e.wait_exit()
    shown = ''.join(line.rstrip() for line in e.screen.display)
    message = re.search(r'blite: the session was not saved: cannot write \S+/\.blite\.cfg: Permission denied', shown)
    print('6 reported:', message is not None)
finally:
    os.chmod(session, 0o644)
print('6 old session kept:', open(session).read() == before)
# A folder that takes no new files: the session is saved all the same. The file keeps its permissions, and a link stays one.
def resave():
    text = open(session).read(); open(session, 'w').write(text + '\n[bookmark]\nnumber = 99\n')
    e = Ed([], cwd=d, cols=80, rows=20); e.send(alt('x')); e.wait_exit(); return 'number = 99' not in open(session).read()
os.chmod(d, 0o555)
try:
    print('6 saved in a read-only folder:', resave())
finally:
    os.chmod(d, 0o755)
os.chmod(session, 0o640); print('6 saved:', resave(), oct(os.stat(session).st_mode & 0o777)); os.chmod(session, 0o644)
os.rename(session, d + '/real.cfg'); os.symlink('real.cfg', session)
print('6 saved through a link:', resave(), os.path.islink(session)); os.remove(session); os.rename(d + '/real.cfg', session)
show_session()

# 7. Only files inside the folder tree: a session naming files outside it ("../", an absolute path, a window and a bookmark)
#    opens none of them, and a file outside opened from the command line is not recorded.
outside = suite_folder('t_session_outside')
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
e = Ed([], cwd=d, cols=80, rows=20)
window_titles = [line.strip('─═ ') for line in e.screen.display if '═' in line or '──' in line]
print('7', e.status().strip()[:30], '| windows:', window_titles[:2])
print('7 buffers:', buffer_list())
e.send(alt('j')); e.type('1'); e.send('enter'); print('7 bookmark 1 ->', e.status().strip()[:30])
e.send(alt('x')); e.wait_exit()
e = Ed([outside + '/secret.txt', 'my file.txt'], cwd=d, cols=80, rows=20)
e.send('down', 'down')
e.send(alt('x')); e.wait_exit()
print('7 paths now:', [line for line in open(session).read().splitlines() if line.startswith(('path', 'current'))])
print('7 outside named:', 'secret' in open(session).read())
shutil.rmtree(outside, ignore_errors=True)

# 8. Where the project file is. Started in a subfolder, blite uses the one above, with paths from the project folder; the
#    comments before the first section and other sections (settings) are kept, and stay the same over repeated exits.
open(session, 'w').write('# my project\n\n[settings]\n# a comment of mine\ntab_width = 4\n\n\n')
e = Ed(['other file.c', '../my file.txt'], cwd=d + '/sub dir', cols=80, rows=20)
e.send('down', 'down')
e.send(alt('x')); e.wait_exit()
show_session()
e = Ed([], cwd=d + '/sub dir', cols=80, rows=20)
print('8 from sub dir:', e.status().strip()[:30], '| buffers:', buffer_list())
e.send(alt('x')); e.wait_exit()
before = open(session).read()
e = Ed([], cwd=d, cols=80, rows=20)
e.send(alt('x')); e.wait_exit()
print('8 unchanged by another exit:', open(session).read() == before)

# 9. Only on request: without a project file nothing is written, and one deleted while blite runs is not created again.
os.remove(session)
e = Ed(['my file.txt'], cwd=d + '/sub dir', cols=80, rows=20)
e.send('down'); e.send(alt('x')); e.wait_exit()
print('9 without .blite.cfg:', sorted(n for n in os.listdir(d) + os.listdir(d + '/sub dir') if n.startswith('.')))
open(session, 'w').close()
e = Ed(['my file.txt'], cwd=d, cols=80, rows=20)
os.remove(session)
e.send(alt('x')); e.wait_exit()
print('9 deleted while running:', os.path.exists(session))

# 10. A project file blite cannot read is reported at start and never written.
open(session, 'w').write('[settings]\ntab_width = 4\n')
os.chmod(session, 0)
try:
    e = Ed(['my file.txt'], cwd=d, cols=130, rows=20)
    print('10', re.sub(r'/tmp/\S+', 'PATH', e.status().strip())[:90])
    e.send(alt('x')); e.wait_exit()
finally:
    os.chmod(session, 0o644)
print('10 kept:', repr(open(session).read()))

# 11. A file named on the command line never costs the session its buffers: one outside the project is shown in the current window
#     but not recorded, and the buffer that was current stays the session's. [file] sections from before are dropped.
shutil.rmtree(outside, ignore_errors=True)
os.makedirs(outside)
open(outside + '/big.log', 'w').write('log\n' * 30)
open(session, 'w').write('[settings]\ntab_width = 4\n[session]\nversion = 2\ncurrent = "my file.txt"\n'
                         '[buffer]\npath = "closed.txt"\nline = 2\n[buffer]\npath = "my file.txt"\nline = 7\n'
                         '[bookmark]\nnumber = 2\npath = "closed.txt"\nline = 3\n'
                         '[file]\npath = "sub dir/other file.c"\nline = 4\n')
e = Ed(['+9', outside + '/big.log'], cwd=d, cols=80, rows=20)
print('11', e.status(), '|', titles().strip('═ '), '| buffers:', buffer_list())
e.send(alt('x')); e.wait_exit()
show_session()

# 12. With a split, a named file takes the current window and leaves the other alone; a buffer already open is not opened twice.
open(session, 'w').write('[session]\nversion = 2\ncurrent = "my file.txt"\n'
                         '[buffer]\npath = "closed.txt"\n[buffer]\npath = "my file.txt"\nline = 7\n'
                         '[split]\ndirection = side-by-side\n[window]\npath = "my file.txt"\nline = 7\ncurrent = yes\n'
                         '[window]\npath = "my file.txt"\nline = 20\n')
e = Ed(['closed.txt', 'sub dir/other file.c', 'new.txt'], cwd=d, cols=80, rows=20)
print('12', titles(), '| buffers:', buffer_list())
e.send(alt('x')); e.wait_exit()

# 13. A deleted buffer is gone from the project file; --no-restore leaves the saved session as it was.
e = Ed([], cwd=d, cols=80, rows=20)
e.send('cminus'); e.send(alt('x')); e.wait_exit()
before = open(session).read()
print('13 buffers kept:', re.findall(r'\[buffer\]\npath = (.*)', before), '| [file]:', '[file]' in before)
e = Ed(['--no-restore', outside + '/big.log'], cwd=d, cols=80, rows=20)
print('13 --no-restore buffers:', buffer_list())
e.send(alt('x')); e.wait_exit()
print('13 session untouched:', open(session).read() == before)
shutil.rmtree(outside, ignore_errors=True)

# 14. Read-only buffers: "true" when asked for, "disk" when the file is, and no field once the buffer can be changed. A "disk"
#     buffer follows the file at the next start; --readonly leaves the session's other buffers alone.
def read_only_fields():
    return re.findall(r'\[buffer\]\npath = "([^"]*)"(?:\n(?!\[|read-only)[^\n]*)*(?:\nread-only = (\S+))?', open(session).read())
def access(): return re.search(r' (RO|RW)\b', e.screen.display[-1]).group(1)
for name in ('asked.txt', 'disk.txt', 'free.txt'):
    open(d + '/' + name, 'w').write('text\n')
os.chmod(d + '/disk.txt', 0o444)
open(session, 'w').write('[session]\nversion = 2\n[buffer]\npath = "free.txt"\n[buffer]\npath = "disk.txt"\n')
e = Ed(['--readonly', 'asked.txt'], cwd=d, cols=130, rows=20)
print('14', access(), end=' ')
e.send(alt('x')); e.wait_exit(); print(read_only_fields())
os.chmod(d + '/disk.txt', 0o644)
e = Ed(['asked.txt'], cwd=d, cols=130, rows=20)
print('14', access(), end=' ')
e.send('f10'); e.type('read_only off\r'); print(access(), end=' ')
e.send(alt('x')); e.wait_exit(); print(read_only_fields())

# 15. --new-session makes the current folder a project, also inside another project (whose settings then no longer apply); it
#     keeps a file that is there, and creates nothing with an error, with --help or from BLITE_FLAGS.
import subprocess
def run(args, **env):
    r = subprocess.run([os.environ.get('BL_BIN', 'blite')] + args, cwd=inner, capture_output=True, text=True, stdin=subprocess.DEVNULL,
                       env=dict(os.environ, XDG_CONFIG_HOME=NO_CONFIG, **dict({'BLITE_FLAGS': ''}, **env)))
    return r.returncode, (r.stderr or r.stdout).split('\n')[0].replace(inner, 'INNER')
def ruler():
    e.send('f10'); e.type('ruler\r')
    return re.sub(r'\s{3,}.*$', '', e.status().strip())
inner = d + '/inner'
os.makedirs(inner)
inner_cfg = inner + '/.blite.cfg'
open(inner + '/in.txt', 'w').write('text\n')
open(session, 'w').write('[settings]\nruler = 40\n')
for args, env in ((['-s', '--bad'], {}), (['-s', '--help'], {}), ([], {'BLITE_FLAGS': '-s'})):
    print('15', args, env, run(args, **env), 'created:', os.path.exists(inner_cfg))
e = Ed(['in.txt'], cwd=inner, cols=100, rows=12); print('15 outer project:', ruler()); e.close()
e = Ed(['-s', 'in.txt'], cwd=inner, cols=100, rows=12); print('15 new project:', ruler())
e.send(alt('x')); e.wait_exit()
print('15', re.findall(r'path = (.*)', open(inner_cfg).read()), '| outer unchanged:', open(session).read() == '[settings]\nruler = 40\n')
open(inner_cfg, 'a').write('[settings]\nruler = 50\n')
e = Ed(['--new-session'], cwd=inner, cols=100, rows=12); print('15 again:', e.line(0).strip('═ '), '|', ruler())
e.send(alt('x')); e.wait_exit()
os.remove(inner_cfg); os.chmod(inner, 0o555)
try:
    print('15 read-only folder:', run(['-s']))
finally:
    os.chmod(inner, 0o755)

# 16. restore_session = no neither restores nor saves; --restore-session (or --restore) overrides it, and --no-restore-session
# (or --no-restore, -n) overrides a file without it.
text = '[settings]\nrestore_session = no\n[session]\nversion = 2\n[buffer]\npath = "in.txt"\n'
open(inner_cfg, 'w').write(text)
for args in ([], ['--restore'], ['--restore-session']):
    open(inner_cfg, 'w').write(text)
    e = Ed(args, cwd=inner, cols=100, rows=12)
    print('16', args, repr(e.line(0).strip('═ ')), end=' ')
    e.send(alt('x')); e.wait_exit(); print('file unchanged:', open(inner_cfg).read() == text)
open(inner_cfg, 'w').write(text.replace('= no', '= yes'))
for args in ['-n'], ['--no-restore'], ['--no-restore-session']:
    e = Ed(args, cwd=inner, cols=100, rows=12); print('16', args, repr(e.line(0).strip('═ '))); e.close()

# 17. F10 wrap is kept for each buffer: "ruler", the column, or no field when it is off; a bad value skips the buffer.
def wrap_fields():
    return re.findall(r'\[buffer\]\npath = "([^"]*)"(?:\n(?!\[|wrap)[^\n]*)*(?:\nwrap = (\S+))?', open(session).read())
def typed_width(name):
    e.send(alt('e')); e.type(name); e.send('enter', 'cpgdn', 'end')
    e.type(' ' + ' '.join(['word'] * 20)); return max(len(e.line(i).rstrip()) for i in range(1, 8))
for name in ('ruler.txt', 'column.txt', 'off.txt'):
    open(d + '/' + name, 'w').write('start\n')
open(session, 'w').write('[session]\nversion = 2\n')
e = Ed(['--ruler', '41', 'ruler.txt', 'column.txt', 'off.txt'], cwd=d, cols=130, rows=20)
for name, command in ('ruler.txt', 'wrap on'), ('column.txt', 'wrap 30'), ('off.txt', 'wrap 30'), ('off.txt', 'wrap'):
    e.send(alt('e')); e.type(name); e.send('enter', 'f10'); e.type(command); e.send('enter')
e.send(alt('x')); e.wait_exit(); print('17', wrap_fields())
e = Ed(['--ruler', '41'], cwd=d, cols=130, rows=20)
print('17 widths:', [typed_width(name) for name in ('ruler.txt', 'column.txt', 'off.txt')])
e.send(alt('x')); e.send('n'); e.wait_exit()
open(session, 'w').write('[session]\nversion = 2\n[buffer]\npath = "ruler.txt"\nwrap = x\n[buffer]\npath = "off.txt"\nwrap = 0\n'
                         '[buffer]\npath = "column.txt"\nwrap = 25\n')
e = Ed([], cwd=d, cols=130, rows=20); print('17 bad values:', buffer_list()); e.close()
