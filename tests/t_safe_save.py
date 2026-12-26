from harness import *
import os, shutil, stat, time

# Saving writes a new file next to the old one and renames it over it, so that a failure never leaves half a file. Where that
# would change what the file is (a hard link) or can't be done (a folder that takes no new files), the file is written in place.
d = suite_folder(); os.makedirs(d)
ARGS = ['--no-restore', '--no-backups', '--no-auto-reload']
def start(name, args=ARGS):
    global e
    e = Ed(args + [name], cwd=d, cols=100, rows=12)
# A long wait: typing thousands of keys first takes a while in a sanitizer build.
def popup_text(): return ' '.join(' '.join(l.strip(' ║') for l in e.screen.display if '║' in l).split())
def save():
    """Saves, and returns the message: of the error popup if one opened (and closes it), else of the status line."""
    e.send(alt('w')); end = time.time() + 60
    while 'Write' not in e.status() and 'Write' not in popup_text():
        assert time.time() < end, e.status(); e.pump(0.05)
    message = popup_text()
    if message:
        e.send('esc'); return message
    return e.status().split('  ')[0].strip()
def edit_and_save(text='new '): e.type(text); message = save(); e.close(); return message
def leftovers(folder=d): return sorted(n for n in os.listdir(folder) if '.blite-' in n)
def mode(path): return oct(stat.S_IMODE(os.stat(path).st_mode))

# An ordinary file is replaced (a new inode), keeps its permissions, and no temporary file is left.
open(d + '/a.txt', 'w').write('old\n'); os.chmod(d + '/a.txt', 0o640); inode = os.stat(d + '/a.txt').st_ino
start('a.txt'); print('save:', edit_and_save())
print('replaced', os.stat(d + '/a.txt').st_ino != inode, 'mode', mode(d + '/a.txt'), repr(open(d + '/a.txt').read()), leftovers())

# A new file gets the usual permissions, 0666 less the umask: 022 (the harness sets it), and a stricter one.
start('new.txt'); edit_and_save('x'); print('new file, umask 022:', mode(d + '/new.txt'))
os.umask(0o077); start('private.txt'); edit_and_save('x'); os.umask(0o022); print('new file, umask 077:', mode(d + '/private.txt'))

# Extended attributes stay (where the file system has them).
open(d + '/x.txt', 'w').write('old\n')
try:
    os.setxattr(d + '/x.txt', 'user.blite_test', b'kept'); has_xattr = True
except OSError:
    has_xattr = False
start('x.txt'); edit_and_save()
print('extended attribute:', os.getxattr(d + '/x.txt', 'user.blite_test') if has_xattr else 'not supported here')

# A symbolic link stays a link, and the file it leads to gets the text.
os.makedirs(d + '/real'); open(d + '/real/t.txt', 'w').write('old\n'); os.symlink('real/t.txt', d + '/link.txt')
start('link.txt'); edit_and_save()
print('link still a link:', os.path.islink(d + '/link.txt'), repr(open(d + '/real/t.txt').read()), leftovers(d + '/real'))

# A file with two names (a hard link) is written in place, so that both names have the new text.
open(d + '/h1.txt', 'w').write('old\n'); os.link(d + '/h1.txt', d + '/h2.txt'); inode = os.stat(d + '/h1.txt').st_ino
start('h1.txt'); edit_and_save()
print('hard link: same inode', os.stat(d + '/h1.txt').st_ino == inode, 'other name', repr(open(d + '/h2.txt').read()))

# A folder that takes no new files, with a file that may be written: in place.
os.makedirs(d + '/locked'); open(d + '/locked/l.txt', 'w').write('old\n'); os.chmod(d + '/locked', 0o555)
start('locked/l.txt'); print('locked folder:', edit_and_save(), repr(open(d + '/locked/l.txt').read()))
os.chmod(d + '/locked', 0o755)

# A file that may not be written (made so while Blite has it open) is not replaced, though its folder would let Blite.
open(d + '/ro.txt', 'w').write('old\n'); start('ro.txt'); os.chmod(d + '/ro.txt', 0o444)
print('no permission:', edit_and_save(), repr(open(d + '/ro.txt').read()), leftovers()); os.chmod(d + '/ro.txt', 0o644)

# A full disk (here a limit on file sizes, which fails writes the same way): the old file is kept whole, and the error is shown.
wrapper = d + '/limited.sh'
blite = os.path.abspath(os.environ.get('BL_BIN', 'blite'))
open(wrapper, 'w').write('#!/bin/sh\ntrap "" XFSZ\nulimit -f 4\nexec %s "$@"\n' % blite)
os.chmod(wrapper, 0o755)
open(d + '/big.txt', 'w').write('old\n')
binary = os.environ.get('BL_BIN'); os.environ['BL_BIN'] = wrapper
start('big.txt'); e.type('x' * 3000); e.send('enter'); e.type('y' * 3000); print('full disk:', save()); e.close()
os.environ['BL_BIN'] = binary or 'blite'
print('kept whole:', repr(open(d + '/big.txt').read()), leftovers())

# Blite's own save doesn't look like a change by another program, and another program's change is still seen afterwards.
open(d + '/w.txt', 'w').write('old\n')
start('w.txt', ['--no-restore', '--no-backups']); e.type('new '); save(); e.pump(1.0)
print('after saving:', e.status().split('  ')[0].strip())
open(d + '/w.txt', 'w').write('from outside\n'); e.pump(1.5)
print('after a change outside:', e.status().split('  ')[0].strip(), repr(e.line(1)))
e.close()

# The backup still has the old text.
open(d + '/b.txt', 'w').write('old\n'); start('b.txt', ['--no-restore', '--backups']); edit_and_save()
print('backup:', repr(open(d + '/b.txt.bak').read()), repr(open(d + '/b.txt').read()))
print('ok safe save')
