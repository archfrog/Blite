from harness import *
import os, shutil

# Moving and deleting by words: Ctrl+Left, Ctrl+Right, Ctrl+Backspace and Alt+Backspace stop at words and at punctuation.
d='/tmp/t_words'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
def start(text, *keys):
    global e
    open(d+'/w.txt', 'w', newline='').write(text); e = Ed(['--no-restore', '--no-backups', 'w.txt'], cwd=d, cols=100, rows=14); e.send(*keys)
def place(): return e.cursor()[0], e.cursor()[1] + 1
def saved(): e.send(alt('w')); e.wait_status('Write successful.'); e.close(); return open(d+'/w.txt', newline='').read()
def stops(key):
    """Every place the cursor stops at, until it stays."""
    found = [place()]
    while len(found) < 60:
        e.send(key)
        if place() == found[-1]: break
        found.append(place())
    return found
def both(text):
    """The stops from the start to the end; the way back must have the same ones. Shown as ^ below the text."""
    start(text); right = stops('cright'); end = place(); left = stops('cleft'); e.close()
    assert [p for p in left if p != end and p != (1, 1)] == [p for p in right if p != end and p != (1, 1)][::-1], (right, left)
    return right
def show(text):
    places = both(text + '\n'); print(text); print(''.join('^' if (1, x) in places else ' ' for x in range(1, places[-1][1] + 1)))
for text in ('insert ("All rights reserved.\\n");', 'if (a == b && !c->d[i] || x<<=2) // --- note ---', '_a1.b-2 +3.14 $x @y #z', "  C:\\dir\\file.txt  ../a/b  it's",
             'blåbær "æøå" naïve', '((a))  !!  ?!?  ...', 'word'): show(text)
print('lines', both('one\n\n   \n  (two)\nthree\n')); print('empty', both('')); print('blanks', both('  \n  \n'))
print('tabs', both('\ta\t\tb\n')); print('wide', both('中文 a 😀😀 b\n')); print('marks', both('e\u0301a (\u0301( ❤\ufe0f❤\ufe0f x\n'))
# The example in BRIEF's manual: from "rights" to All, and then to the quote.
start('insert ("All rights reserved.\\n");\n', *['right'] * 13); e.send('cleft'); assert place() == (1, 10); e.send('cleft'); assert place() == (1, 9); e.close()
# From inside a word, inside a run of the same character, white space, and beyond the end of the line.
start('alpha  ----  beta\ngamma\n', 'right', 'right'); e.send('cright'); assert place() == (1, 8), place(); e.send('right', 'right', 'cright'); assert place() == (1, 14)
e.send('left', 'cright'); assert place() == (1, 14); e.send('left', 'left', 'left', 'left', 'cleft'); assert place() == (1, 8), place()
e.send('end', *['right'] * 5); e.send('cleft'); assert place() == (1, 14), place(); e.send('end', *['right'] * 5); e.send('cright'); assert place() == (2, 1), place(); e.close()
# Deleting uses the same stops; a line with only blanks before the cursor loses them; at the start or end of a line, lines are joined; undo takes back one press.
def deleted(text, key, presses, *keys): start(text, *keys); e.send(*[key] * presses); return saved()
line = 'x = foo.bar(a, "b");'
for presses in range(1, 8): print('Ctrl+Bksp', presses, repr(deleted(line, 'cbksp', presses, 'end')), ' Alt+Bksp', repr(deleted(line, 'abksp', presses)))
assert deleted('insert ("All rights\n', 'cbksp', 1, *['right'] * 13) == 'insert ("rights\n'
assert deleted('   x\n', 'cbksp', 1, 'right', 'right', 'right') == 'x\n' and deleted('a\nb\n', 'cbksp', 1, 'down') == 'ab\n' and deleted('a\nb\n', 'abksp', 1, 'end') == 'ab\n'
assert deleted('alpha beta\n', 'cbksp', 1, 'right', 'right') == 'pha beta\n' and deleted('alpha beta\n', 'abksp', 1, 'right', 'right') == 'albeta\n'
start('foo.bar\n', 'end', 'cbksp', 'cbksp'); assert e.line(1) == 'foo'; e.send('kp*'); assert e.line(1) == 'foo.'; e.send('kp*'); assert e.line(1) == 'foo.bar'; e.close()
print('ok words')
