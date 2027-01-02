from harness import *
import os, random, shutil

# F10 reform: breaks the lines of the marked paragraphs, or of the current one, at the ruler, at a given column, or at column 70.
d = suite_folder(); os.makedirs(d)
def start(text, *keys, name='r.txt', args=[]):
    global e, file
    file = d + '/' + name; open(file, 'w', newline='').write(text)
    e = Ed(['--no-restore', '--no-strip-empty-lines'] + args + [name], cwd=d, cols=110, rows=40); e.send(*keys)
def f10(command): e.send('f10'); e.type(command); e.send('enter'); return e.status().split('   ')[0].strip()
def saved(): e.send('esc', alt('w')); e.wait_written(); e.close(); return open(file, newline='').read()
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
# A word that may not start a line goes down with the one before it, so no line is wider than the margin (REFORM-BUG-1: they
# stayed on the line, past it): "keypad's + - *" and "use `/`" (no letters: it could be a rule such as "----") as a whole.
show('kept together', "ordinary keys arrive but the keypad's + - * and Ctrl+Enter don't\n\nwhat is typed at the prompts may use `/` too\n", 'reform 36')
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
# Fences whose language is md or markdown are reformed as Markdown, text and txt as plain paragraphs (Mikael's choice), each from
# a fresh start and in any case, with ``` or ~~~; a fence inside them stays, and so does every other fence, one without a language
# too. As on GitHub, a fence ends at the first fence line as long as its own, so one inside it needs a shorter one. After such a
# fence the text around it goes on as before it: here the list item's paragraph.
fenced = '''Before the fences, a paragraph that is long enough to be broken
````md
# A heading in the fence that is longer than the margin
A paragraph in the fence that is long enough to be broken here
* An item in the fence that is long enough to be broken
```c
code in a fence in the fence stays as it is, however long
```
| a table | in the fence | longer than the margin |
|:--|:--|:--|
````

~~~ Text
A plain paragraph in a text fence, long enough to be broken
# not a heading here but a comment that is long enough
~~~

```MarkDown
A paragraph in a fence of three, long enough to be broken
```
after the first fence line of three, the text is outside again

```
A fence without a language stays as it is, however long it is
```

```python
print("a fence of code stays as it is, however long it is")
```

* A list item that is long enough to be broken
  ```txt
  text in the item that is long enough to be broken
  ```
  more of the item after the fence, long enough to be broken
'''
result = show('fences', fenced, name='r.md')
start(result, alt('l'), 'cpgdn', name='r.md'); print('again:', f10('reform 36')); e.close()
show('a text fence in a text file', 'Before it\n```text\nplain text in the fence that is long enough to be broken\n```\n')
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
# F10 wrap: a word typed past the margin reformats the paragraph as reform does, and typing goes on after it.
def wrapped(text, command, typed, *keys, name='r.txt', args=[]):
    start(text, name=name, args=args); message = f10(command); e.send(*keys); e.type(typed)
    print('wrap', repr(command), message, place(), [e.line(i).rstrip() for i in range(1, 7) if e.line(i).strip()]); return e
wrapped('', 'wrap 20', 'The quick brown fox jumps over the lazy dog and runs away into the woods.')
e.send(alt('u')); print('undo', [e.line(i).rstrip() for i in range(1, 6)]); e.close()
wrapped('one two three four five six\nseven eight\n', 'wrap 20', 'INSERTED ', 'home', *['right'] * 4).close()
wrapped('// a comment\nint x;\n', 'wrap', ' that goes on and on past the ruler here', 'end', name='r.c',
        args=['--ruler', '31']).close()
wrapped('* item\n', 'wrap 20', ' with many words that will wrap twice at least', 'end', name='r.md').close()
wrapped('', 'wrap 10', 'Spaces      past the margin wait for a word').close()
wrapped('', 'wrap 10', 'unbreakable_words_stay_whole then more').close()
e = wrapped('', 'wrap 20', 'aaa bbb ccc ddd eee', args=['--ruler', '11']); f10('ruler 16'); e.type(' fff')
print('fixed margin', e.line(1), '|', e.line(2)); e.close()
e = wrapped('', 'wrap', 'aaa bbb ccc ddd eee', args=['--ruler', '11']); f10('ruler 16'); e.type(' fff')
print('follows the ruler', e.line(1), '|', e.line(2)); e.close()
start('a\n'); print([f10(c) for c in ('wrap', 'wrap', 'wrap on', 'wrap off', 'wrap 0', 'wrap 10000', 'wrap x')]); e.close()
# Only the buffer it was given for; a read-only buffer, pasting and Ctrl+R repeat.
start('b\n', name='other.txt'); e.close()
start('a\n'); f10('wrap 10'); e.send(alt('e')); e.type('other.txt'); e.send('enter', 'end'); e.type(' one two three four')
print('other buffer', e.line(1).rstrip()); e.close()
start('a\n', args=['--readonly']); print(f10('wrap 10'), end=' | '); e.send('end'); e.type(' one two')
print(e.status().split('   ')[0].strip()); e.close()
start('a\n'); f10('wrap 10'); e.send('end', ctrl('r')); e.type('30'); e.type('x')
print('repeat', [e.line(i).rstrip() for i in range(1, 4)]); e.close()
print('ok reform')
