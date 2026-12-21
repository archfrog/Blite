from harness import *
import os, re, shutil

# Undo as in BRIEF 3.1 (tried in it, step by step): moves of the cursor and marks are undo steps too. Unlike there, redo still works
# after moving the cursor.
d='/tmp/t_undo'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
def start(text=None, options=[]):
    global e
    if text is None: text = ''.join('line %d of the file\n' % i for i in range(1, 101))
    open(d + '/a.txt', 'w').write(text)
    e = Ed(['--no-restore', '--no-backups'] + options + ['a.txt'], cwd=d, cols=100, rows=24)
def place(): return tuple(int(n) for n in re.search(r'Line: (\d+)  Char: (\d+)', e.status()).groups())
def size():
    found = re.search(r'Size: ([\dx ]*\d)', e.status())
    return found.group(1) if found else None
def message(): return re.sub(r'\s{3,}.*$', '', e.status().strip())
def modified(): return '*' in e.line(0)
def undo_places(count):
    places = []
    for i in range(count): e.send(alt('u')); places.append(place()[0])
    return places

# 1. Moves: the latest are undone one at a time, older ones five at a time, as soon as there are ten in a row.
for count, expected in (3, [3, 2, 1]), (9, [9, 8, 7, 6, 5, 4, 3, 2, 1]), (14, [14, 13, 12, 11, 10, 9, 8, 7, 6, 1]), \
                       (15, [15, 14, 13, 12, 11, 6, 1]), (22, [22, 21, 20, 19, 18, 17, 16, 11, 6, 1]):
    start(); e.send(*['down'] * count); assert place() == (count + 1, 1), place()
    places = undo_places(len(expected)); assert places == expected, (count, places)
    e.send(alt('u')); assert message() == 'Nothing to undo.' and place() == (1, 1), e.status()
    for expected_place in ([count + 1] + expected[:-1])[::-1]: e.send(ctrl('u')); assert place()[0] == expected_place, (count, place(), expected_place)
    e.send(ctrl('u')); assert message() == 'Nothing to redo.' and place()[0] == count + 1 and not modified(), e.status(); e.close()
# A mark or a change of the text in between starts a new row.
for key in alt('m'), 'x':
    start(); e.send(*['down'] * 7); e.send(key); e.send(*['down'] * 7)
    places = undo_places(15); assert places == [14, 13, 12, 11, 10, 9, 8, 8, 7, 6, 5, 4, 3, 2, 1], (key, places)
    assert size() is None and not modified(); e.close()
print('moves: ok')

# 2. Every kind of move is a step: PgDn, End, going to a line and searching; undo goes back to where they started.
start(); e.send('pgdn', 'end'); e.send(alt('g')); e.type('50\r'); assert place()[0] == 50, e.status()
e.send('f5'); e.type('line 70\r'); assert place()[0] == 70, e.status()
e.send(alt('u')); assert place()[0] == 50; e.send(alt('u')); assert place()[0] < 50 and place()[1] > 1, place()
e.send(alt('u')); assert place()[0] > 1 and place()[1] == 1; e.send(alt('u')); assert place() == (1, 1)
e.send('up', 'left', 'home'); e.send(alt('u')); assert message() == 'Nothing to undo.', e.status()   # keys that move nothing are no steps
e.close(); print('other moves: ok')

# 3. Marks: Mikael's example first. Setting, removing and changing a mark are steps, and so is copying, which removes it.
start(); e.send(alt('m'), 'down', 'down'); assert size(), e.status()
e.send(alt('u')); assert place() == (2, 1) and size(); e.send(alt('u')); assert place() == (1, 1) and size()
e.send(alt('u')); assert size() is None and message() == 'Undone.', e.status(); e.send(alt('u')); assert message() == 'Nothing to undo.', e.status()
e.send(ctrl('u')); assert size() and place() == (1, 1); e.send(ctrl('u')); assert size() and place() == (2, 1); e.close()
start(); e.send(alt('m'), 'down', alt('m')); assert size() is None
e.send(alt('u')); assert size() and place() == (2, 1); e.send(alt('u')); assert size() and place() == (1, 1); e.send(alt('u')); assert size() is None; e.close()
for name, keys in {'escape': ['esc'], 'copy': ['kp+'], 'other kind': [alt('l')], 'cut': ['kp-'], 'delete': ['del'], 'typed over': ['x']}.items():
    start(); e.send(alt('c'), 'down', 'right', 'right'); before = size(), place(), e.text().split('\n')[1:5]; assert before[0] == '2 x 3', before
    e.send(*keys); after = size(), place(), e.text().split('\n')[1:5]; assert after != before, name
    e.send(alt('u')); assert (size(), place(), e.text().split('\n')[1:5]) == before and not modified(), (name, before, e.text())
    e.send(ctrl('u')); assert (size(), place(), e.text().split('\n')[1:5]) == after, (name, after, e.text()); e.close()
print('marks: ok')

# 4. Redo after moving and marking: only a change of the text throws it away. A buffer whose text is the file's is not modified.
start('one\ntwo\n'); e.type('ab'); e.send(alt('u')); assert e.line(1) == 'one' and not modified()
e.send('down', 'right', alt('m')); assert not modified(); e.send(ctrl('u')); assert e.line(1) == 'abone' and modified() and place() == (1, 3), e.text()
e.send(alt('u')); assert e.line(1) == 'one' and place() == (1, 1) and not modified(), e.text()
e.send('down'); e.type('x'); e.send(ctrl('u')); assert message() == 'Nothing to redo.' and e.line(1) == 'one', e.text(); e.close()
start('one\ntwo\n'); e.type('x'); e.send(alt('w'), 'down', 'down', 'up'); assert not modified()
e.send(alt('u'), alt('u'), alt('u')); assert not modified() and place() == (1, 2), e.status(); e.send(alt('u')); assert modified() and e.line(1) == 'one'
e.send(ctrl('u')); assert not modified() and e.line(1) == 'xone'; e.close()
print('redo and modified: ok')

# 5. Typing is still undone word by word, a pasted text at once, and redo puts the cursor where the command left it.
start('\n'); e.type('foo(bar) baz'); e.send(alt('u')); assert e.line(1) == 'foo(bar)', e.line(1); e.send(alt('u')); assert e.line(1) == ''
e.send(ctrl('u'), ctrl('u')); assert e.line(1) == 'foo(bar) baz' and place() == (1, 13); e.close()
start('one\ntwo\n'); e.send('\x1b[200~x\ny\x1b[201~'); after = place(); e.send(alt('u')); assert e.line(1) == 'one' and place() == (1, 1)
e.send(ctrl('u')); assert e.line(2) == 'yone' and place() == after; e.close()

# 6. Ctrl+R repeats: every repetition is a step, and undoing with it too.
start(); e.send(ctrl('r')); e.type('4'); e.send('down'); assert place() == (5, 1); e.send(alt('u')); assert place() == (4, 1)
e.send(ctrl('r')); e.type('3'); e.send(alt('u')); assert place() == (1, 1); e.send(ctrl('r')); e.type('4'); e.send(ctrl('u')); assert place() == (5, 1); e.close()

# 7. A read-only buffer: moves and marks can be undone, changes from before it was read-only can't.
start(); e.type('x'); e.send(alt('w')); e.wait_status('Write'); e.send('f10'); e.type('read_only on\r'); assert ' RO ' in e.status(), e.status(); e.send('down', alt('m')); e.send(alt('u')); assert size() is None
e.send(alt('u')); assert place() == (1, 2); e.send(alt('u')); assert 'read-only' in message() and e.line(1).startswith('xline'), e.status()
e.send(ctrl('u')); assert place() == (2, 2), e.status(); e.close()

# 8. Each buffer has its own steps, and changing buffers or windows is none.
open(d + '/b.txt', 'w').write('b1\nb2\nb3\n'); start(); e.send('down', alt('e')); e.type('b.txt\r'); e.send('down', 'down', alt('u')); assert place() == (2, 1)
e.send(alt('u')); assert place() == (1, 1); e.send(alt('u')); assert message() == 'Nothing to undo.' and e.line(1) == 'b1', e.status()
e.send(alt('n')); assert place() == (2, 1) and e.line(1).startswith('line 1 '); e.send(alt('u')); assert place() == (1, 1)
e.send(alt('u')); assert message() == 'Nothing to undo.', e.status(); e.close()
print('repeat, read-only and buffers: ok')

# 9. A very long way: many moves cost the undo of text nothing, and all of it can be undone.
start(); e.type('first'); e.send('esc')
for i in range(30): os.write(e.fd, (K['down'] * 40 + K['up'] * 40).encode()); e.pump(0.05)
e.settle(2); e.send(ctrl('r')); e.type('900'); e.send(alt('u')); e.wait_status('Nothing to undo.', 20); assert e.line(1).startswith('line 1 ') and not modified(), e.text(); e.close()
print('many moves: ok')
