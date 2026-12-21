from harness import *
import os, random, shutil

# F10 reform: breaks the lines of the marked paragraphs, or of the current one, at the ruler, at a given column, or at column 70.
d = '/tmp/t_reform'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
def start(text, *keys, name='r.txt', args=[]):
    global e, file
    file = d + '/' + name; open(file, 'w', newline='').write(text)
    e = Ed(['--no-restore', '--no-strip-empty-lines', name] + args, cwd=d, cols=110, rows=40); e.send(*keys)
def f10(command): e.send('f10'); e.type(command); e.send('enter'); return e.status().split('   ')[0].strip()
def saved(): e.send('esc', alt('w')); e.wait_status('Write successful.'); e.close(); return open(file, newline='').read()
def place(): y, x = e.cursor(); return y, x + 1
def show(label, text, command='reform 36', *keys, **more):
    start(text, *(keys or (alt('l'), 'cpgdn')), **more); message = f10(command); result = saved()
    print('---', label + ':', message); print(result, end=''); return result

words = 'one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen\n'
# The margin: 70, one column before the ruler, or as asked for.
for command, args in ('reform', []), ('reform', ['--ruler', '41']), ('reform 20', ['--ruler', '41']):
    result = show(command + ' ' + ' '.join(args), words, command, 'home', args=args); print('widest', max(map(len, result.split('\n'))))
start('aaa bbb ccc\n')
for command in 'reform x', 'reform 0', 'reform -5', 'reform 10000', 'reform 99999999999999999999', 'reform 7 8': print(command + ':', f10(command))
print(f10('reform 11'), '/', f10('reform 1')); print([e.line(i) for i in range(1, 5)]); e.close()
# Without a mark, only the paragraph with the cursor.
two = words + '\n' + words
for keys in ['home'], ['down', 'down']: show('one paragraph', two, 'reform 60', *keys)
for text, keys in ('a b\n\nc\n', ['down']), ('a b\n', ['down'] * 4), ('', ['home']), ('----\n', ['home']):
    start(text, *keys); print(f10('reform 1')); assert '*' not in e.line(0); e.close()
# Joining, indentation, spaces after sentences, long words, and words that would mean something at the start of a line.
show('joined', 'One\ntwo\nthree.\nFour\n\n  Indented first\nand the others not, as in a book of old\n')
show('two spaces', 'Some people do.  They write two.\nOthers\ndo not.\n\nOne only. As here.\nAnd here.\n')
show('long words', 'See https://example.org/a/very/long/address/that/does/not/fit for more\n')
show('line starts', 'one two three four five six seven ei - dash\n\none two three four five six seven eigh 12. number\n')
show('widths', 'See 日本語 and 中文字 words with 😀 emoji widths here now, e\u0301e\u0301e\u0301 too\n')
show('lists', '* An item that is long enough to be broken\n* Two\n  joined\n  1. Nested item that is long enough to break\n\n10) Ten that is long enough to be broken too\n')
# Comments, also without a mark: the code next to them is left alone.
comments = '''/*
 * One two three four five six seven eight nine ten.
 * Eleven.
 *
 * - an item that is long enough to be broken here
 *
 *     some_code(that, is, not, touched, at, all);
 */
/* A single line that is much too long for this margin */
/* Without stars, and also too long for it,
   on two lines */
/** Text of Javadoc that is long enough to be broken.
 * @param x the x of the thing, long enough to break
 * @return nothing
 */
  // Slashes one two three four five six seven
  // more
//no space after the slashes, and too long for it
# A shell comment that is too long for the margin
-- An SQL comment that is too long for the margin
> A quotation that is too long for the margin
> > And one in it that is too long for the margin
'''
show('comments', comments, name='r.c')
show('a comment in code', 'int a;\n// One two three four five six\n// seven eight\nint b;\nint c;\n', 'reform 20', 'down', name='r.c')
# Markdown: only paragraphs, list items and quotations change.
markdown = '''---
title: something that is longer than the margin is
---
# A heading that is longer than the margin of it
Text under it that is long enough to be broken
```
code in a fence that is longer than the margin
```
    not code, as it is indented
* An item that is long enough to be broken here

      code in the item, longer than the margin

| a table | with rows | longer than the margin |
|:--|:--|:--|

a table | without | outer | bars | long enough
--- | --- | --- | --- | ---
one | two | three | four | five six seven eight

    indented code that is longer than the margin is

A line break of two spaces at the end of it  
stays, and one with a backslash does it too\\
as here.

<div class="something longer than the margin">
text in HTML that is longer than the margin is
</div>

[link]: https://example.org/longer-than-the-margin-is
> A quotation that is long enough to be broken
# Not a comment sign here, but another heading
'''
result = show('Markdown', markdown, name='r.md')
start(result, alt('l'), 'cpgdn', name='r.md'); print(f10('reform 36')); e.close()
# Only the marked lines, in every kind of block; it stays marked, so that it can be reformatted again.
lines = 'aa bb\ncc dd\nee ff\ngg hh\nii jj\n'
for mark in 'l', 'm', 'a', 'c':
    start(lines, 'down', 'right', alt(mark), 'down', 'down', 'right'); print('Alt+' + mark.upper(), f10('reform 100'), end=' '); size = 'Size:' in e.status()
    print(place(), size, f10('reform 5'), place(), repr(saved()))
start(lines, 'down', 'down', 'down', alt('l'), 'up', 'up'); f10('reform 100'); print('marked upward', place(), f10('reform 5'), place(), repr(saved()))
start(lines, 'down', alt('l'), 'down'); e.send('f5'); e.type('d'); e.send('enter'); f10('reform 2'); print('locked', place(), f10('reform 100'), place(), repr(saved()))
# The cursor stays at its character, a bookmark and the text below move along, and undo is one step.
text = words + '\nlast\n'
start(text, 'down', 'down', alt('1'), 'up', 'up', *['cright'] * 9); assert place() == (1, 46)
f10('reform 20'); after = place(); shown = [e.line(i).rstrip() for i in range(1, 12)]; print('cursor', after, shown[after[0] - 1][after[1] - 1:])
e.send(alt('j')); e.type('1'); e.send('enter'); print('bookmark', e.line(place()[0]).strip())
e.send(alt('u'), alt('u')); assert e.line(1).strip() == text.split('\n')[0][:110].strip() and place() == (1, 46), (place(), e.text())
e.send(ctrl('u')); assert [e.line(i).rstrip() for i in range(1, 12)] == shown and place() == after, place(); print('undo and redo: ok'); e.close()
start(words, args=['--readonly']); print(f10('reform')); e.close()
start('a b c\r\nd e f\r\n', alt('l'), 'down'); f10('reform 3'); print(repr(saved()))
# Random text: no character but the blanks changes, the lines fit, and doing it again changes nothing.
seed = random.Random(7)
for name in 'r.txt', 'r.md', 'r.c':
    parts = [seed.choice(['', '', '* ', '  ', '> ', '1. ', '// ', '# ', '    ']) + ' '.join(seed.choice(['a', 'bcd', 'efghi.', '-', '|', '12.', '*', '#', '日本', '`x`', '//'])
             for i in range(seed.randint(0, 14))) for line in range(200)]
    text = '\n'.join(parts) + '\n'; start(text, alt('l'), 'cpgdn', name=name); f10('reform 24'); again = f10('reform 24'); result = saved()
    signs = str.maketrans('', '', ' \n>/#'); assert text.translate(signs) == result.translate(signs), name
    print('random', name, again)
print('ok reform')
