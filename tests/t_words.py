from harness import *
import os, re, shutil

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
# The example in BRIEF's manual (page 39), with the line as BRIEF's COPYRITE.CB has it: from "rights" to All, then to the quote.
start('insert ( "  All rights reserved.\\n" );\n', *['right'] * 16); e.send('cleft'); assert place() == (1, 13), place()
e.send('cleft'); assert place() == (1, 10), place(); e.close()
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
# BRIEF 3.1 itself, measured in DOSEMU on a C file: from Home, the places (0-based characters) where each Ctrl+Right stopped, and
# from End each Ctrl+Left, until the cursor left the line (["line", [line, character]]) or the line's length + 2 presses were done.
BRIEF_C = [
    ('a+)b', [1, 3, ["line", [1, 0]]], [3, 1, 0, 0, 0, 0]),
    ('x == y', [2, 5, ["line", [2, 0]]], [5, 2, 0, ["line", [0, 3]]]),
    ('x = -y;', [2, 4, 5, 6, ["line", [3, 0]]], [6, 5, 4, 2, 0, ["line", [1, 5]]]),
    ('foo(bar, baz);', [3, 4, 7, 9, 12, ["line", [4, 0]]], [12, 9, 7, 4, 3, 0, ["line", [2, 6]]]),
    ('a->b.c', [1, 3, 4, 5, ["line", [5, 0]]], [5, 4, 3, 1, 0, ["line", [3, 12]]]),
    ('p[i]++;', [1, 2, 3, ["line", [6, 0]]], [3, 2, 1, 0, ["line", [4, 5]]]),
    ('if (!a && b || c)', [3, 5, 7, 10, 12, 15, 16, ["line", [7, 0]]], [16, 15, 12, 10, 7, 5, 3, 0, ["line", [5, 3]]]),
    ('/* comment */', [3, 11, ["line", [8, 0]]], [11, 3, 0, ["line", [6, 16]]]),
    ('----====', [["line", [9, 0]]], [0, ["line", [7, 11]]]),
    ('a  b', [3, ["line", [10, 3]]], [3, 0, ["line", [8, 0]]]),
    ('   indented', [3, ["line", [11, 0]]], [3, ["line", [9, 3]]]),
    ('x) ;', [1, 3, ["line", [12, 0]]], [3, 1, 0, ["line", [10, 3]]]),
    ('end.', [3, ["line", [13, 0]]], [3, 0, ["line", [11, 3]]]),
    ('12.5e3 x_1', [2, 3, 7, ["line", [14, 0]]], [7, 3, 2, 0, ["line", [12, 3]]]),
    ('"hello, world"', [1, 6, 8, 13, ["line", [15, 0]]], [13, 8, 6, 1, 0, ["line", [13, 7]]]),
    ('a+b', [1, 2, 2, 2, 2], [2, 1, 0, ["line", [14, 13]]]),
]
open(d+'/WORDS.C', 'w').write(''.join(line + '\n' for line, right, left in BRIEF_C))
e = Ed(['--no-restore', 'WORDS.C'], cwd=d, cols=100, rows=30)
def position():
    m = re.search(r'Line: (\d+)  Char: (\d+)', e.status()); return int(m.group(1)) - 1, int(m.group(2)) - 1
def presses(n, length, start, key):
    e.send(alt('g')); e.type(str(n + 1)); e.send('enter', start); found = []
    for i in range(length + 2):
        e.send(key, wait=0.05); line, character = position()
        if line != n:
            found.append(['line', [line, character]]); break
        found.append(character)
    return found
for n, (line, right, left) in enumerate(BRIEF_C):
    assert presses(n, len(line), 'home', 'cright') == right, (line, 'Ctrl+Right', presses(n, len(line), 'home', 'cright'), right)
    assert presses(n, len(line), 'end', 'cleft') == left, (line, 'Ctrl+Left', presses(n, len(line), 'end', 'cleft'), left)
e.close()
print('as BRIEF:', len(BRIEF_C), 'lines of C')
# Alt+Shift+Right and Alt+Shift+Left: from a bracket to its partner, from elsewhere to the brackets of the pair around the
# cursor. Brackets in strings and character literals don't count; one without a partner is passed over.
code = 'int f(int a[3])\n{\n    if (a[0] > (b))\n    {\n        g(")", \'(\', "\\")(");\n    }\n    x = (1 ] + 2);\n}\n'
BR, BL = '\x1b[1;4C', '\x1b[1;4D'
def bracket(*keys):
    start(code, *keys); y, x = e.cursor(); s = e.status().split('   ')[0].strip(); e.close()
    lines = code.split('\n'); line = lines[y - 1] if y <= len(lines) else ''; return y, x + 1, line[x:x + 1], s
for label, keys in (('( to )', ['right'] * 5 + [BR]), (') to (', ['right'] * 14 + [BL]), ('{ to }', ['down', BR]),
                    ('} to {', ['down'] * 7 + [BL]), ('around, forward', ['down', 'down', 'end', BR]),
                    ('around, backward', ['down', 'down', 'end', BL]), ('strings and literals', ['down'] * 4 + ['end', BL]),
                    ('strings, forward', ['down'] * 4 + [*['right'] * 9, BR]), ('stray ]', ['down'] * 6 + [*['right'] * 8, BR]),
                    ('no partner', ['down'] * 6 + [*['right'] * 11, BL]),
                    ('below the end', ['cpgdn', 'down', 'down', BL]), ('none before', [BL]), ('none after', ['cpgdn', BR])):
    print('bracket,', label + ':', bracket(*keys))
print('ok words')
