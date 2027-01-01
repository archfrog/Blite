from harness import *
import os, re, shutil

d = suite_folder(); os.makedirs(d)
def saved(name, data, args=[], cfg=None, keys=[alt('w')]):
    if os.path.exists(d+'/.blite.cfg'):
        os.remove(d+'/.blite.cfg')
    if cfg is not None:
        open(d+'/.blite.cfg','w').write(cfg)
    open(d+'/'+name,'wb').write(data)
    e = Ed(['--no-backups'] + args + [name], cwd=d)
    # Alt+W writes only a changed buffer: typing a letter and deleting it changes it, and leaves the text as it was.
    e.type('x'); e.send('bksp')
    e.send(*keys)
    e.wait_status('Write successful.')
    e.close()
    return open(d+'/'+name,'rb').read()
# Empty lines at the end of the file are removed when saving, unless --no-strip-empty-lines or strip_empty_lines = no is given, and
# never in diff/patch files. EMPTY is empty, as this is the default.
EMPTY = []
KEEP = ['--no-strip-empty-lines']
for data, expected in ((b'a\n\n\n', b'a\n'), (b'a\n', b'a\n'), (b'a', b'a'), (b'\n\na\n\nb\n\n', b'\n\na\n\nb\n'), (b'a\r\n\r\n\r\n', b'a\r\n'),
                       (b'a\r\r', b'a\r'), (b'caf\xe9\n\n', b'caf\xe9\n'), (b'\xef\xbb\xbfa\n\n', b'\xef\xbb\xbfa\n'), (b'\n\n\n', b''), (b'\n', b'\n'), (b'', b''),
                       (b'a\n\t\n\n', b'a\n\t\n'), (b'a\n\n  ', b'a\n\n  ')):
    assert saved('l.txt', data, args=EMPTY) == expected, (data, open(d + '/l.txt', 'rb').read())
    assert saved('l.txt', data, args=KEEP) == data, data
assert saved('l.c', b'a  \n \n\t\n\n', args=EMPTY + ['--strip-trailing']) == b'a\n'
assert saved('l.md', b'a  \n \n\n', args=EMPTY + ['--strip-trailing']) == b'a  \n \n'
for name in ('l.patch', 'l.diff', 'L.REJ'): assert saved(name, b' a\n \n\n\n', args=EMPTY + ['--strip-trailing']) == b' a\n \n\n\n', name
assert saved('l.txt', b'a\n\n', cfg='[settings]\nstrip_empty_lines = no\n') == b'a\n\n'
assert saved('l.txt', b'a\n\n', cfg='[settings]\nstrip_empty_lines = no\n', args=['--strip-empty-lines']) == b'a\n'
os.remove(d+'/.blite.cfg')
# Lines added in a file whose last line has no ending: the line before the empty ones keeps the ending it got, and only that.
assert saved('l.txt', b'a', args=EMPTY, keys=['end', 'enter', 'enter', 'enter', alt('w')]) == b'a\n'
assert saved('l.txt', b'a', args=EMPTY, keys=['end', 'enter', alt('w')]) == b'a\n'
# The current window's cursor stays where it was, now below the end; another window's follows the removed lines up to the last
# line. Undo brings the lines back, and redo removes them again.
open(d+'/v.txt','w').write('one\ntwo\n\n\n\n')
e = Ed(['--no-backups', 'v.txt'] + EMPTY, cwd=d, cols=100, rows=24)
e.type('x'); e.send('bksp')  # Alt+W writes only a changed buffer
e.send('cpgdn'); assert 'Line: 5' in e.status(), e.status(); e.send('f3', 'down', 'cpgdn', alt('w')); e.wait_status('Write successful.')
assert 'Line: 5  ' in e.status(), e.status(); e.send('f1', 'up'); assert 'Line: 2  ' in e.status(), e.status()
e.send('kp*', 'cpgdn'); assert 'Line: 5  ' in e.status() and 'v.txt*' in e.line(0), (e.status(), e.line(0))
e.send(ctrl('u'), 'cpgdn'); assert 'Line: 2  ' in e.status() and 'v.txt*' not in e.line(0), (e.status(), e.line(0)); e.close()
assert open(d+'/v.txt').read() == 'one\ntwo\n'
# Pasting columns into the last line adds no empty line: the cursor goes below the end, where nothing is added.
assert saved('l.txt', b'xy\n12\n', args=EMPTY, keys=[alt('c'), 'kp+', 'down', 'ins', alt('w')]) == b'xy\nx12\n'
print("ok empty last lines")
