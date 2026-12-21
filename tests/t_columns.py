from harness import *
import os, re, shutil

# Column blocks: Space moves their text, and the cursor after pasting them.
d='/tmp/t_columns'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
aa = 'aa aa aa\n' * 4
def start_marked(text, mark):
    global e
    open(d+'/b.txt', 'w').write(text)
    e = Ed(['--no-restore', '--no-backups', 'b.txt'], cwd=d, cols=110, rows=14)
    e.send(*mark)
def search(pattern, key='f5'): e.send(key); e.type(pattern); e.send('enter'); return place()
def again(count): return [(e.send('sf5'), place())[1] for i in range(count)]
def place(): return '%d:%d' % (e.cursor()[0], e.cursor()[1] + 1)
def message(): return e.status().split('  ')[0].strip()
MATCH_COLOR = 'ffd700'  # a search match in the block is part of it
def marked():
    """The cells with the block's background, as {line: 'first-last'}."""
    cells = {}
    for y in range(1, 13):
        columns = [x + 1 for x in range(110) if e.screen.buffer[y][x].bg in (block_color, MATCH_COLOR)]
        if columns: cells[y] = '%d-%d' % (columns[0], columns[-1])
    return cells
start_marked(aa, [alt('l'), 'right']); block_color = e.screen.buffer[1][5].bg; e.close()
# Space moves the text of a column block to the right, and the block with it; undo and redo take both back and forth.
def lines(count): return [e.line(i).rstrip() for i in range(1, count + 1)]
table = 'ab  cd\nabcdef\nab\n\nabcdefgh\nend\n'
MARK = ['right', 'right', alt('c'), 'down', 'down', 'down', 'down', 'right']           # columns 3-4 of lines 1-5
UPWARD = ['down', 'down', 'down', 'down', 'right', 'right', 'right', alt('c'), 'up', 'up', 'up', 'up', 'left']
def state(): return lines(6), marked(), place()
for label, mark in ('downward', MARK), ('upward', UPWARD):
    start_marked(table, mark); states = [state()]
    for i in range(3): e.type(' '); states.append(state())
    assert states[1][0] == ['ab   cd', 'ab cdef', 'ab', '', 'ab cdefgh', 'end'], states[1]
    assert states[3][0] == ['ab     cd', 'ab   cdef', 'ab', '', 'ab   cdefgh', 'end'] and states[3][1][5] == '6-7', states[3]
    for expected in reversed(states[:-1]): e.send('kp*'); assert state() == expected, (label, 'undo', state(), expected)
    for expected in states[1:]: e.send(ctrl('u')); assert state() == expected, (label, 'redo', state(), expected)
    e.send('esc'); e.send('kp*'); assert state() == states[3], state()   # removing the mark is a step of its own
    e.send('kp*'); assert state() == states[2], state()
    e.close()
# A locked block too, with the cursor in it or elsewhere.
start_marked(table, MARK); search('c'); locked = state(); e.send('cpgdn'); at_end = place(); e.type(' ')
assert lines(2) == ['ab   cd', 'ab cdef'] and marked()[2] == '4-5' and place() == at_end, state()
e.send('kp*'); assert (lines(6), marked()) == locked[:2], state(); e.close()
# Nothing to move: no change, and the block stays. Overwrite mode: Space overwrites. Without a column block: as before.
start_marked('a\nb\n', ['right', 'right', 'right', alt('c'), 'down']); before = state(); e.type(' '); assert state() == before and '*' not in e.screen.display[0], state(); e.close()
start_marked(table, MARK + [alt('i')]); e.type(' '); assert lines(5) == ['ab  cd', 'abcdef', 'ab', '', 'abc efgh'], lines(5); e.close()
start_marked(table, ['down', alt('l'), 'down']); e.type(' '); assert lines(3) == ['ab  cd', 'abcdef', ' ab'], lines(3); e.close()
# Tab indents the whole lines, as BRIEF's manual says.
start_marked(table, MARK); e.send('tab'); assert lines(5) == [' ' * 8 + 'ab  cd', ' ' * 8 + 'abcdef', ' ' * 8 + 'ab', '', ' ' * 8 + 'abcdefgh'], lines(5); e.close()
# Read-only, and a left edge inside a tab and after a wide character.
start_marked(table, MARK); e.send('f10'); e.type('read_only on'); e.send('enter'); e.type(' '); assert lines(1) == ['ab  cd'] and 'read-only' in e.status(), e.status(); e.close()
start_marked('\tx\nabcdefghij\n', ['right', 'right', alt('c'), 'down']); e.type(' '); assert lines(2) == [' ' * 9 + 'x', 'ab cdefghij'], lines(2); e.close()
start_marked('a\u4e2db\nabcd\n', ['right', 'right', alt('c'), 'down']); e.type(' '); e.send('esc', alt('w')); print('wide:', repr(open(d + '/b.txt').read())); e.close()
print('moving a column block: ok')
# After pasting columns the cursor is below them, in the same column, so that pasting again, or Ctrl+R, goes on downward.
start_marked('ab\n12\n34\n56\n', [alt('c'), 'kp+', 'down', 'right', 'ins']); assert lines(4) == ['ab', '1a2', '34', '56'] and place() == '3:2', state()
e.send('ins'); assert lines(4) == ['ab', '1a2', '3a4', '56'] and place() == '4:2', state()
e.send('ins'); assert lines(4) == ['ab', '1a2', '3a4', '5a6'] and place() == '5:2', state()
e.send('ins'); assert lines(5)[4] == ' a' and place() == '6:2', state()                      # lines are added at the end
for i in range(4): e.send('kp*')
assert lines(6) == ['ab', '12', '34', '56', '', ''] and place() == '2:2', state()
for i in range(2): e.send(ctrl('u'))
assert lines(4) == ['ab', '1a2', '3a4', '56'] and place() == '4:2', state(); e.close()
start_marked('abc\n123\n456\n789\nxyz\n', [alt('c'), 'down', 'kp+', 'end', 'ins']); print('pasted two lines:', lines(5), place()); e.close()
start_marked('ab\n' + '12\n' * 6, [alt('c'), 'kp+', 'down', 'right', ctrl('r')]); e.type('5'); e.send('ins'); assert lines(7) == ['ab'] + ['1a2'] * 5 + ['12'] and place() == '7:2', state(); e.close()
print('cursor after pasting columns: ok')
