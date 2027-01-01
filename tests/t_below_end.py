from harness import *
import os, re, shutil

# Lines below the end of the file, as in BRIEF: the cursor can go there, they are empty, and only inserting text adds them.
d = suite_folder(); os.makedirs(d)
ARGS = ['--no-restore', '--no-backups', '--no-clipboard']
def start(text=b'one\ntwo\n', name='v.txt', rows=12, args=()):
    global e
    open(d + '/' + name, 'wb').write(text)
    e = Ed(ARGS + list(args) + [name], cwd=d, cols=90, rows=rows)
def place():
    m = re.search(r'Line: (\d+)  Char: (\d+)', e.status()); return '%s:%s' % m.groups()
def modified(): return 'v.txt*' in e.line(0)
def save():
    e.send(alt('w')); e.wait_written(); return open(d + '/v.txt', 'rb').read()
def down(count): e.send(*['down'] * count)

# Down goes on below the end; only moving changes nothing, and Up comes back.
start(); down(4); print('Down 4:', place(), 'modified', modified()); assert place() == '5:1' and not modified()
e.send('right', 'right'); print('Right 2:', place()); e.send('up', 'up', 'up'); print('Up 3:', place()); e.close()

# Typing below the end adds the empty lines up to it, and pads to the cursor's column; undo takes it all back, in one step.
start(); down(4); e.send('right', 'right'); e.type('x'); print('typed:', place(), 'modified', modified())
e.send('kp*'); print('undone:', place(), 'modified', modified()); assert not modified() and place() == '5:3'
e.type('x'); assert save() == b'one\ntwo\n\n\n  x\n'; e.close()
# Also in overstrike mode, and Tab, as in BRIEF.
start(); down(3); e.send(alt('i')); e.type('y'); assert save() == b'one\ntwo\n\ny\n'; e.close()
start(); down(2); e.send('tab'); print('Tab:', place(), 'modified', modified()); e.close()

# Keys that would add or remove lines do nothing below the end, as in BRIEF.
for label, keys, after in (('Enter', ['enter'], '6:1'), ('Del', ['del'], '5:3'), ('Alt+D', [alt('d')], '5:3'),
                           ('Alt+K', [alt('k')], '5:3'), ('Ctrl+K', [ctrl('k')], '5:1'), ('Ctrl+Right', ['cright'], '5:3'),
                           ('Ctrl+Backspace', ['cbksp'], '5:1'), ('Alt+Backspace', ['abksp'], '5:3'), ('End', ['end'], '5:1'),
                           ('Ctrl+Left', ['cleft'], '2:1')):
    start(); down(4); e.send('right', 'right'); e.send(*keys)
    print('%-15s %s  modified %s' % (label, place(), modified())); assert place() == after and not modified(), (label, place())
    e.close()
# Backspace at the start of a line below the end goes to the end of the line above, joining nothing.
start(); down(2); e.send('bksp'); print('Backspace on the first line below:', place(), 'modified', modified())
down(3); e.send('home', 'bksp'); print('Backspace further down:', place(), 'modified', modified()); assert not modified()
e.close()

# PgDn goes below the end, but the last line stays on the window's top row (unlike BRIEF); Ctrl+PgDn goes to the real end.
start(rows=10)
for i in range(3):
    e.send('pgdn'); print('PgDn', place(), repr(e.line(1)))
e.send('cpgdn'); print('Ctrl+PgDn', place()); e.send('pgup', 'pgup'); print('PgUp', place(), repr(e.line(1))); e.close()

# Pasting lines below the end adds no empty line after them; the cursor goes below them.
start(); e.send(alt('l'), 'kp+'); down(3); e.send('ins'); print('lines pasted:', place()); assert save() == b'one\ntwo\n\none\n'
e.send('ins'); assert save() == b'one\ntwo\n\none\none\n'; e.close()
# Pasting columns too; the cursor goes below them, in the same column, without an empty line for it.
start(); e.send(alt('c'), 'right', 'kp+', 'home'); down(3); e.send('right', 'right', 'ins'); print('columns pasted:', place())
assert save() == b'one\ntwo\n\n  on\n'; e.send('ins'); assert save() == b'one\ntwo\n\n  on\n  on\n'; e.close()
# And characters.
start(); e.send(alt('m'), 'right', 'right', 'kp+', 'home'); down(4); e.send('ins'); print('characters pasted:', place())
assert save() == b'one\ntwo\n\n\none\n'; e.close()

# A character block that reaches below the end ends at the end of the last line; a line block keeps its lines there (see below).
start(); down(1); e.send(alt('l')); down(3)
print('line block below the end:', re.search(r'Size: \d+', e.status()).group(), place())
e.send('kp+', 'cpgup', 'ins'); assert save() == b'two\n\n\n\none\ntwo\n'; e.close()
start(); e.send(alt('m')); down(4); e.send('right', 'kp-'); print('cut to below the end:', place()); assert save() == b''
e.close()
start(); down(3); e.send(alt('m')); e.send('up', 'up', 'up')
print('marked from below the end:', re.search(r'Size: \d+', e.status()).group())
e.send('kp+', 'cpgup', 'ins'); assert save() == b'one\ntwoone\ntwo\n'; e.close()

# Searching from below the end starts at the end of the text.
start(); down(4); e.send('f5'); e.type('one'); e.send('enter')
print('F5 from below the end:', e.status().split('  ')[0].strip(), place())
e.send('af5'); e.type('two'); e.send('enter'); print('Alt+F5 from below the end:', place()); e.close()

# Another window on the same file keeps its cursor below the end while the text changes.
start(); e.send('f3', 'right'); down(5); e.send('f1', 'left', alt('d'), 'f1', 'right')
print('other window after Alt+D in the first one:', place()); e.type('z'); print(save()); e.close()

# Saving with strip_empty_lines removes the empty lines, and the cursor stays where it was, now below the end (after a change, as
# Alt+W writes only a changed buffer).
start(b'one\n\n\n', args=['--strip-empty-lines']); e.type('x'); e.send('bksp', 'cpgdn'); print('strip on save:', save(), place()); e.close()

# Alt+G and F10 goto_line to a line past the end go to the last line and say so; what isn't a line number moves nothing and says
# so, as in BRIEF (BRIEF itself went below the end, to its limit there, without a word).
def go(keys, answer):
    e.send('cpgup', *keys); e.type(answer); e.send('enter'); message = e.status().split('   ')[0].strip()
    e.send('end'); return place(), message                                     # End shows the fields again, on the same line
start(b''.join(b'L%d\n' % i for i in range(1, 201)))
answers = ['2000', ' 200 ', '201', '5', '99999999999', '9' * 30, '0', '-3', 'abc', '12x', '  ', '']
for keys, answer in [([alt('g')], answer) for answer in answers] + [(['f10'], 'goto_line ' + n) for n in ('2000', '7', 'x')]:
    print('go to %r:' % answer, *go(keys, answer))
e.send('cpgup', 'f10'); e.type('goto_line'); e.send('enter'); print('goto_line alone asks:', e.status().strip()[:12])
e.type('9'); e.send('enter'); print('then:', place()); e.close()
print('ok below end')

# A line or column block that goes on below the end, as in BRIEF 3.1 (tried in it): its lines below the end are copied, cut and
# written as empty lines, and drawn as marked, but there is no text in them to change. Cutting one that lies entirely below the end
# used to delete the file's last line.
def pasted(first, below, key):
    start(); down(first - 1); e.send(alt('l')); down(below); e.send(key, 'cpgup', 'ins'); text = save(); e.close(); return text
for first, below, key, expected in [(2, 1, 'kp+', b'two\n\none\ntwo\n'), (2, 2, 'kp+', b'two\n\n\none\ntwo\n'),
                                    (2, 2, 'kp-', b'two\n\n\none\n'), (4, 1, 'kp-', b'\n\none\ntwo\n')]:
    result = pasted(first, below, key); assert result == expected, (first, below, key, result)
start(args=['--no-highlight-line']); down(1); e.send(alt('l')); down(2)
block_color = e.screen.buffer[2][5].bg; marked = [e.screen.buffer[y][5].bg == block_color for y in range(1, 6)]
assert marked == [False, True, True, True, False] and 'Size: 6' in e.status(), (marked, e.status())
e.send(alt('w')); e.type('w.txt'); e.send('enter'); e.wait_status('Write successful.'); e.close()
assert open(d + '/w.txt', 'rb').read() == b'two\n\n\n', open(d + '/w.txt', 'rb').read()
start(); down(1); e.send(alt('c'), 'right'); down(1); assert 'Size: 2 x 2' in e.status(), e.status()
e.send('kp+', 'cpgup', 'ins'); assert [e.line(1), e.line(2)] == ['twone', '  two'], e.text(); e.close()
# Entirely below the end: nothing changes, and searching finds nothing in it.
def f10(command): e.send('f10'); e.type(command); e.send('enter')
for mark, change in [(alt('l'), lambda: e.send('tab')), (alt('l'), lambda: e.send('stab')), (alt('l'), lambda: e.send('del')),
                     (alt('l'), lambda: f10('toupper')), (alt('l'), lambda: f10('sort')), (alt('l'), lambda: f10('reform')),
                     (alt('c'), lambda: e.send('right', 'del')), (alt('c'), lambda: e.type(' '))]:
    start(b'zero\none\n\ttwo ' + b'words ' * 14 + b'\n'); before = e.text(); down(4); e.send(mark); down(1); change()
    assert not modified() and e.text().split('\n')[1:4] == before.split('\n')[1:4], (mark, e.text(), e.status()); e.close()
start(); down(3); e.send(alt('l')); down(1); e.send('f5'); e.type('one'); e.send('enter')
assert 'Pattern not found in the block.' in e.status(), e.status()
e.send('f6'); e.type('one'); e.send('enter'); e.type('x'); e.send('enter'); e.wait_status('Pattern not found in the block.')
assert not modified(), e.text(); e.close()
print('ok blocks below the end')

# The cursor goes at most the window's height less one below the last line, so that the last line can still be on the window's top
# row (BRIEF stopped there too, but used the screen's height in every window); nothing scrolls the last line out of the window.
def top_and_place(): return e.line(1), place()
start(rows=12); down(40); print('Down 40:', top_and_place()); assert top_and_place() == ('two', '11:1'), top_and_place()
e.send('up'); assert top_and_place() == ('two', '10:1'), top_and_place()
e.send('pgdn', 'pgdn'); assert top_and_place() == ('two', '11:1'), top_and_place(); e.close()
start(b''.join(b'L%d\n' % i for i in range(1, 31)), rows=12); e.send('pgdn', 'pgdn', 'pgdn', 'pgdn')
print('PgDn x4 in 30 lines:', top_and_place())
assert top_and_place() == ('L30', '39:1'), top_and_place()
e.send(ctrl('e'), ctrl('e')); assert e.line(1) == 'L30', e.text(); e.close()                  # Ctrl+E scrolls no further
# Each window has its own limit; one that gets smaller brings its cursor back to it, with the last line still in it.
start(rows=24); down(40); assert top_and_place() == ('two', '23:1'), top_and_place()
e.send('f3', 'down'); rows = [i for i, l in enumerate(e.screen.display) if l.startswith('two')]
print('after splitting:', place(), 'rows with the last line:', rows)
assert len(rows) == 2 and int(place().split(':')[0]) < 23, e.text()
e.send('f1', 'down'); down(40); print('Down 40 in the lower window:', place()); e.close()
print('ok the limit below the end')
