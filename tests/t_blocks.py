from harness import *
import os, re, shutil

# Search and translate in marked blocks: they stay inside them, and lock them.
d = suite_folder(); os.makedirs(d)

# Translate in a marked block changes nothing outside it: with a column block, only the columns, on lines of any length.
def in_block(label, text, mark, pattern, replacement, answers, key='f6', keep=False):
    """Marks with the keys `mark`, translates, and prints the text (tabs as they are saved)."""
    global e
    open(d+'/b.txt', 'w').write(text)
    e = Ed(['--no-restore', '--no-backups', 'b.txt'], cwd=d, cols=110, rows=14)
    e.send(*mark); e.send(key); e.type(pattern); e.send('enter'); e.type(replacement); e.send('enter')
    for answer in answers: e.type(answer)
    message = e.status().split('  ')[0].strip()
    if keep: return message
    e.send(*[key for key in mark if key in MARKS]); assert 'Size:' not in e.status(), e.status()   # the block is locked: unmark it
    e.send(alt('w')); e.wait_status('Write'); e.close()
    print('block', label + ':', repr(open(d+'/b.txt').read()), message)
aa = 'aa aa aa\n' * 4
MARKS = [alt(c) for c in 'lmac']
COLUMNS = ['down', 'right', 'right', 'right', alt('c'), 'down', 'right']       # lines 2-3, the second "aa"
in_block('lines', aa, ['down', alt('l'), 'down'], 'aa', 'X', 'g')
in_block('inclusive', aa, ['down', 'right', alt('m'), 'down', 'right'], 'a', 'X', 'g')
in_block('non-inclusive', aa, ['down', 'right', alt('a'), 'down', 'right'], 'a', 'X', 'g')
in_block('columns', aa, COLUMNS, 'a', 'XYZ', 'g')
in_block('columns, backward', aa, COLUMNS, 'a', 'XYZ', 'g', key='af6')
in_block('columns, marked upward', aa, ['down', 'down', 'right', 'right', 'right', 'right', alt('c'), 'up', 'left'], 'a', 'X', 'g')
in_block('columns, one by one', aa, COLUMNS, 'a', 'X', 'nyny')
in_block('columns, backward, one by one', aa, COLUMNS, 'a', 'X', 'nyny', key='af6')
in_block('columns, only one', aa, COLUMNS, 'a', 'X', 'no')
in_block('columns, not found', 'aa bb aa\n' * 4, COLUMNS, 'aa', 'X', '')
in_block('columns, match crossing the edge', aa, COLUMNS, 'a a', 'X', '')
in_block('columns, deleting', aa, COLUMNS, 'a', '', 'g')
in_block('columns, short lines', 'aa aa aa\naaaaa\naa\n\naa aa aa\n',
         ['right', 'right', 'right', alt('c'), 'down', 'down', 'down', 'down', 'right'], 'a', 'X', 'g')
in_block('columns, new lines', aa, COLUMNS, 'a', 'X\\nY', 'g')
in_block('columns, new lines, backward', aa, COLUMNS, 'a', 'X\\nY', 'g', key='af6')
in_block('columns, last line', 'aa aa\naa aa', ['down', 'right', 'right', 'right', alt('c'), 'right'], 'a', 'X', 'g')
# A tab or a double-width character that is only partly inside the columns is outside.
in_block('columns, tabs', 'a\ta\ta\n' * 2, ['end', 'left', 'left', alt('c'), 'down', 'right', 'right'], '[\\ta]', 'X', 'g')
in_block('columns, wide', '漢字漢字\n' * 2, ['right', alt('c'), 'down', 'right', 'right'], '?', 'X', 'g')
# The whole translation is one undo step, and the same block is still marked.
message = in_block('', aa, COLUMNS, 'a', 'X', 'g', keep=True)
e.send(alt('u')); assert [e.line(i) for i in range(1, 5)] == ['aa aa aa'] * 4, e.text()
e.send('f6'); e.type('a'); e.send('enter'); e.type('Y'); e.send('enter'); e.type('g')
assert [e.line(i) for i in range(1, 5)] == ['aa aa aa', 'aa YY aa', 'aa YY aa', 'aa aa aa'], e.text()
e.close(); print('block undo and again: ok')

# Search in a marked block: from its beginning (backward: its end), never outside it. The search locks the block: it stays the same
# when the cursor moves, so it can be searched again, also after a mistake, until the mark is removed.
def start_marked(text, mark):
    global e
    open(d+'/b.txt', 'w').write(text)
    e = Ed(['--no-restore', '--no-backups', 'b.txt'], cwd=d, cols=110, rows=14)
    e.send(*mark)
def search(pattern, key='f5'): e.send(key); e.type(pattern); e.send('enter'); return place()
def again(count): return [(e.send('sf5'), place())[1] for i in range(count)]
def place(): return '%d:%d' % (e.cursor()[0], e.cursor()[1] + 1)
def message(): return e.status().split('  ')[0].strip()
def marked():
    """The cells with the block's background, as {line: 'first-last'}."""
    cells = {}
    for y in range(1, 13):
        columns = [x + 1 for x in range(110) if e.screen.buffer[y][x].bg == block_color]
        if columns: cells[y] = '%d-%d' % (columns[0], columns[-1])
    return cells
start_marked(aa, [alt('l'), 'right']); block_color = e.screen.buffer[1][5].bg; e.close()
BLOCKS = (('lines', ['down', alt('l'), 'down']), ('inclusive', ['down', 'right', alt('m'), 'down', 'right', 'right', 'right']),
          ('non-inclusive', ['down', 'right', alt('a'), 'down', 'right', 'right', 'right']), ('columns', COLUMNS),
          ('columns, marked upward', ['down', 'down', 'right', 'right', 'right', 'right', alt('c'), 'up', 'left']))
for label, mark in BLOCKS:
    for key, direction in (('f5', 'forward'), ('af5', 'backward')):
        start_marked(aa, mark)
        print('search in', label + ',', direction + ':', search('aa', key), again(6), message()); e.close()
# A mistyped word, something else found, and the cursor moved away: the block is the same, and is searched from its beginning.
for label, mark in BLOCKS:
    start_marked('aa ab aa\n' * 5, mark); size = re.search(r'Size: [\dx ]+\d', e.status()).group(0)
    search('ax'); assert message() == 'Pattern not found in the block.', message()
    blocks = [marked()]
    search('a'); again(1); e.send('cpgdn', 'end'); blocks.append(marked())
    first = search('b'); e.send('cpgup'); blocks.append(marked())
    assert blocks[0] == blocks[1] == blocks[2] and size in e.status(), (label, blocks, e.status())
    print('mistakes in', label + ':', blocks[0], first, again(1)); e.close()
# The mark's own key removes the block, another mark key starts a new one, and copying uses all of it.
start_marked(aa, ['down', alt('l'), 'down']); search('aa'); e.send(alt('l')); assert marked() == {} and 'Size:' not in e.status()
e.send('cpgup'); print('after removing the mark:', search('aa'), again(4), message())
e.send(alt('l')); search('aa'); e.send('cpgdn', alt('c')); assert 'Size: 1 x 1' in e.status(), e.status(); e.close()
start_marked('one\ntwo\nthree\nfour\n', ['down', alt('l'), 'down']); search('t'); e.send('kp+', 'cpgup', 'ins')
print('copied after a search:', [e.line(i) for i in range(1, 7)]); e.close()
# The block follows changes: in it, before it, at its edges, and when they are undone.
start_marked(aa * 2, ['down', alt('l'), 'down']); search('aa')
e.send('end', 'enter'); e.type('aa'); changes = [marked()]
e.send('cpgup', 'end', 'enter'); changes.append(marked())
e.send(alt('u')); changes.append(marked()); e.send(*[alt('u')] * 4); changes.append(marked())
e.send('cpgup', alt('d')); changes.append(marked()); e.send(alt('d')); changes.append(marked())
e.send(alt('d')); changes.append(marked()); print('lines, changed:', changes, 'Size:' in e.status()); e.close()
start_marked('one two three\n' * 3, ['down'] + ['right'] * 4 + [alt('a')] + ['right'] * 3); search('w')
changes = [marked()]
e.type('xx'); changes.append(marked()); e.send('home'); e.type('yy'); changes.append(marked())
e.send('cpgup', 'end', 'enter'); changes.append(marked()); e.send('cpgdn'); e.type('z'); changes.append(marked())
e.send('cpgup', 'down', 'down', 'home', 'bksp', 'bksp'); changes.append(marked())
print('characters, changed:', changes); e.close()
# Without a mark, everything is searched.
start_marked(aa, ['down']); print('search without a block:', search('aa'), again(9)[-1], message()); e.close()

# F10 toupper and tolower: the current line without a mark, or every kind of block, only inside it; letters outside ASCII too
# (ß has no single capital and stays), undone in one step, and refused in a read-only buffer.
text = 'abc åæø ßx\nÆØÅ Def GHI\nmixed Ünïcode\n'
def case(label, keys, command, args=[]):
    global e
    open(d + '/c.txt', 'w').write(text)
    e = Ed(['--no-restore', '--no-backups'] + args + ['c.txt'], cwd=d, cols=80, rows=10)
    e.send(*keys, 'f10'); e.type(command); e.send('enter')
    shown = [e.line(i) for i in range(1, 4)]; message = e.status().split('   ')[0].strip()
    e.send(alt('u')); undone = [e.line(i) for i in range(1, 4)] == text.split('\n')[:3]
    print('case', command, label + ':', shown, repr(message), '| undone:', undone); e.close()
for command in 'toupper', 'tolower':
    case('line', ['down'], command)
    case('inclusive', ['right', 'right', alt('m'), 'down', 'right', 'right'], command)
    case('non-inclusive', ['right', 'right', alt('a'), 'down', 'right', 'right'], command)
    case('lines', [alt('l'), 'down'], command)
    case('columns', ['right', alt('c'), 'down', 'down', 'right', 'right'], command)
case('read-only', ['down'], 'toupper', ['-r'])

# F10 swap_anchor goes to the other end of the block and back, for every kind of block and one marked upward: the marked cells
# stay the same. Without a block it says so; in a locked block (after a search in it) it goes to the block's start, then its end.
def swap(): e.send('f10'); e.type('swap_anchor'); e.send('enter'); return place()
words = 'one two three\nfour five six\nseven eight nine\n'
for label, mark in [('lines', ['down', 'right', alt('l'), 'down', 'right', 'right']),
                    ('inclusive', ['down', 'right', alt('m'), 'down', 'right', 'right']),
                    ('non-inclusive', ['down', 'right', alt('a'), 'down', 'right', 'right']),
                    ('columns', ['down', 'right', alt('c'), 'down', 'right', 'right']),
                    ('columns, marked upward', ['down', 'down', 'right', 'right', 'right', alt('c'), 'up', 'left', 'left']),
                    ('inclusive, marked upward', ['down', 'down', 'right', 'right', 'right', alt('m'), 'up', 'left', 'left'])]:
    start_marked(words, mark); cells = marked(); size = e.status().split('Size:')[1].split()[0]
    places = [place(), swap(), swap()]
    print('swap_anchor', label + ':', ' -> '.join(places), '| same block:', marked() == cells and size in e.status(), cells); e.close()
start_marked(words, []); print('swap_anchor without a block:', swap(), repr(message())); e.close()
start_marked(words, ['down', alt('m'), 'down', 'end']); found = search('i'); print('swap_anchor, locked:', found, repr(message()), '->', swap(), '->', swap(),
      '->', swap(), '| locked still:', 'Size:' in e.status(), marked()); e.close()
start_marked(words, ['down', alt('c'), 'down', 'right', 'right', 'right']); found = search('e')
print('swap_anchor, locked columns:', found, repr(message()), '->', swap(), '->', swap(), '->', swap(), marked()); e.close()
