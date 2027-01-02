from harness import *
import os, re, shutil

# Marks: Esc removes them, and undoing a cut or a deletion of a block brings back the mark.
d = suite_folder(); os.makedirs(d)
aa = 'aa aa aa\n' * 4
COLUMNS = ['down', 'right', 'right', 'right', alt('c'), 'down', 'right']       # lines 2-3, the second "aa"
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
BLOCKS = (('lines', ['down', alt('l'), 'down']), ('inclusive', ['down', 'right', alt('m'), 'down', 'right', 'right', 'right']),
          ('non-inclusive', ['down', 'right', alt('a'), 'down', 'right', 'right', 'right']), ('columns', COLUMNS),
          ('columns, marked upward', ['down', 'down', 'right', 'right', 'right', 'right', alt('c'), 'up', 'left']))
# Esc removes the mark, locked or not, and nothing else; at a question it only cancels that.
for label, mark in BLOCKS:
    start_marked(aa, mark); assert marked() != {}; e.send('esc'); assert marked() == {} and message() == 'Mark removed.', (label, message()); e.close()
start_marked(aa, ['down', alt('l'), 'down']); search('aa'); before = marked(), place()
e.send('f5', 'esc'); assert (marked(), place()) == before, marked()
e.send('f6'); e.type('aa'); e.send('enter'); e.type('X'); e.send('enter', 'esc'); assert marked() == before[0], marked()
e.send('esc'); assert marked() == {} and 'Size:' not in e.status(), e.status(); position = place()
e.send('esc'); assert place() == position and [e.line(i) for i in range(1, 5)] == ['aa aa aa'] * 4, e.text()
e.send('down', 'right', alt('w')); e.wait_written(); e.close(); print('Esc: ok')
# Undoing a cut or a deletion of a block brings back the mark too, as it was; redoing it removes it again.
for label, mark in BLOCKS:
    for key in 'kp-', 'del':
        for locked in False, True:
            start_marked(aa, mark)
            if locked: search('aa'); e.send('cpgdn')
            before = marked(), place(), [e.line(i) for i in range(1, 6)], re.search(r'Size: [\dx ]+\d', e.status()).group(0)
            e.send(key); assert marked() == {} and 'Size:' not in e.status(), (label, key, e.status())
            deleted = [e.line(i) for i in range(1, 6)]; assert deleted != before[2], (label, key)
            for i in range(2):
                e.send('kp*'); size = re.search(r'Size: [\dx ]+\d', e.status())
                after = marked(), place(), [e.line(i) for i in range(1, 6)], size.group(0) if size else ''
                assert after == before, (label, key, locked, before, after)
                e.send(ctrl('u')); assert marked() == {} and [e.line(i) for i in range(1, 6)] == deleted, (label, key, locked)
            e.close()
# The block that came back still follows the cursor. Other changes don't bring back a mark, and a line cut without one has none.
start_marked(aa, ['down', alt('l'), 'down']); e.send('kp-', 'kp*', 'down'); assert list(marked()) == [2, 3, 4], marked()
e.send('esc'); e.type('x'); e.send('kp*'); assert marked() == {}, marked()
e.send('kp-', 'kp*'); assert marked() == {} and [e.line(i) for i in range(1, 5)] == ['aa aa aa'] * 4, e.text(); e.close()
print('undo of a cut block: ok')
# Cutting says "cut", as copying says "copied" (Mikael's choice over BRIEF 3.1's "Block deleted to scrap."): the text isn't gone.
for label, mark in ('line', []), ('block', [alt('l'), 'down']):
    start_marked(aa, mark); e.send('kp-'); print('cut, %s:' % label, e.status().split('   ')[0].strip()); e.close()
