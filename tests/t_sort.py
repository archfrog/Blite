from harness import *
import os, random, shutil, time

# F10 sort: the marked lines or the whole buffer, by the marked columns of a column block.
d='/tmp/t_sort'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
def start(text, *keys, args=[]):
    global e
    open(d+'/s.txt', 'w', newline='').write(text)
    e = Ed(['--no-restore', '--no-backups', '--no-strip-empty-lines'] + args + ['s.txt'], cwd=d, cols=110, rows=20); e.send(*keys)
def f10(command): e.send('f10'); e.type(command); e.send('enter'); return e.status().split('   ')[0].strip()
def place(): return '%d:%d' % (e.cursor()[0], e.cursor()[1] + 1)
def saved(): e.send('esc', alt('w')); e.wait_status('Write successful.'); e.close(); return open(d+'/s.txt', newline='').read()
def sort(text, command, *keys, args=[]): start(text, *keys, args=args); message = f10(command); return saved(), message
fruit = 'pear\nApple\nbanana\nZebra\napple\n\nfig\n'
for command in 'sort', 'sort nocase', 'sort reverse', 'sort nocase reverse', 'sort reverse nocase': print(command, *map(repr, sort(fruit, command)))
for command in 'sort x', 'sort nocase x': result, message = sort(fruit, command); assert result == fruit, result; print(command, message)
# Whole lines of every kind of block. Character blocks include the lines they begin and end in, but not one they end at the start of.
for mark in 'l', 'm', 'a', 'c': print('Alt+' + mark.upper(), *map(repr, sort('d\nc\nb\na\n', 'sort', 'down', 'right', alt(mark), 'down', 'left')))
assert sort('d\nc\nb\na\n', 'sort', 'down', alt('a'), 'down', 'down')[0] == 'd\nb\nc\na\n'
# By columns: short lines first, tabs, wide characters, equal keys in their order, also backwards.
table = 'ann   30 x\nbob    4 y\ncarl  30 z\n\ndora  12 w\n'
for command in 'sort', 'sort reverse': print('columns', command, *map(repr, sort(table, command, *['right'] * 6, alt('c'), *['down'] * 4, 'right')))
print('tabs', repr(sort('1\tz\n22\ta\n333\tm\n', 'sort', *['right'] * 8, alt('c'), 'down', 'down')[0]))
print('wide', repr(sort('中b\nxya\n', 'sort', 'right', alt('c'), 'down')[0]))
# Line endings and the end of the file are kept, and empty lines at the end stay there.
for text, expected in (('b\r\na\r\n', 'a\r\nb\r\n'), ('b\na', 'a\nb'), ('b\na\n\n\n', 'a\nb\n\n\n'), ('\nb\n\na\n', '\n\na\nb\n')): assert sort(text, 'sort')[0] == expected, text
for text in '', 'a\n', '\n\n\n': result, message = sort(text, 'sort'); assert (result, message) == (text, 'Nothing to sort.'), (text, result, message)
print(sort('a\nb\n', 'sort')[1], sort('b\nb\na\na\n', 'sort')[0] == 'a\na\nb\nb\n')
print(sort('ø\nå\næ\nz\n', 'sort')); print(sort('Ø\nå\nø\nÅ\n', 'sort nocase'))
# The cursor, the block and the bookmarks stay; undo and redo are one step; read-only buffers are not sorted.
def lines(): return ''.join(e.line(i) for i in range(1, 5))
start('d\nc\nb\na\n', 'down', 'down', alt('2'), 'up', alt('l'), 'down', 'down'); before = place(); f10('sort')
assert place() == before and 'Size:' in e.status() and lines() == 'dabc', e.text()
e.send('kp*'); assert place() == before and lines() == 'dcba' and '*' not in e.line(0), e.text()
e.send(ctrl('u')); assert place() == before and lines() == 'dabc', e.text()
e.send('esc', 'cpgdn', alt('j')); e.type('2'); e.send('enter'); assert place() == '3:1', place(); e.close()
start(fruit, args=['-r']); print('read-only', f10('sort')); assert e.line(1) == 'pear'; e.close()
# Many lines, in a reasonable time.
numbers = ['%06d' % i for i in range(60000)]; shuffled = numbers[:]; random.Random(1).shuffle(shuffled)
start('\n'.join(shuffled) + '\n'); e.send('f10'); e.type('sort'); begun = time.time(); e.send('enter'); e.wait_status('Sorted 60000 lines.'); seconds = time.time() - begun
assert saved() == '\n'.join(numbers) + '\n' and seconds < 10, seconds
print('60000 lines: ok')
