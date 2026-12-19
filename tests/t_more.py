from harness import *
import os, shutil
d='/tmp/t5'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
open(d+'/u.txt','wb').write('æøå line one\r\n    indented: 日本\r\nthird\r\n'.encode())
open(d+'/l1.txt','wb').write(b'caf\xe9 latin1\n')
e = Ed(['--no-backups','u.txt','l1.txt'], cwd=d)
# autoindent on Enter
e.send('down','end','enter'); e.type('next')
assert e.line(3) == '    next', repr(e.line(3))
# Backspace at col 0 of 'third' (line 5) joins
e.send('down','home','bksp'); print('join:', repr(e.line(4)))
# keystroke macro: F7, type, Home, Down, F7 ; F8 twice
e.send('cpgup','f7'); e.type('>'); e.send('home','down','f7')
e.send('f8','f8'); print([e.line(i) for i in range(1,5)])
# Ctrl-R repeat 3 times 'down'
e.send('cpgup', ctrl('r')); e.type('3'); e.send('down'); print('repeat ->', e.cursor())
# bracketed paste with newlines keeps indentation verbatim
e.send('cpgdn','end'); e.type('\x1b[200~\n  pasted\n    more\x1b[201~')
print('paste:', [e.line(i) for i in range(4,8)])
# Ctrl-K delete to BOL
e.send('cpgup','right','right','right', ctrl('k')); print('C-k:', repr(e.line(1)))
# word delete
e.send(K['abksp']); print('M-Bksp:', repr(e.line(1)))
# Home Home Home / End End End
e.send('pgdn','end','end','end'); print('EEE', e.cursor(), e.status()[-30:])
e.send('home','home','home'); print('HHH', e.cursor())
e.send(alt('w'))
print(repr(open(d+'/u.txt','rb').read()))
e.send(alt('n')); e.send('end'); e.type('!'); e.send(alt('w'))
print(repr(open(d+'/l1.txt','rb').read()))
e.send(alt('f')); print(e.status())
# help
e.send(alt('h')); print(e.line(5)); e.send('esc')
# file completion in Alt-E
e.send(alt('e')); e.type('u'); e.send('tab'); print('complete:', e.status()); e.send('esc')
e.send(alt('x')); print('exit', e.wait_exit())
# vertical ruler (--ruler 10): column 10 gets the ruler's background, text keeps its syntax color, also below the end of the file;
# a column block is drawn over it; F10 ruler moves and removes it; a bad --ruler is reported
open(d+'/r.c','w').write('int main(void) /* comment */\n{\n}\n')
e = Ed(['--colors','256','--ruler','10','--no-restore','r.c'], cwd=d, cols=60, rows=10); e.pump(0.4)
def cells(y, xs): return [(e.screen.buffer[y][x].data, e.screen.buffer[y][x].fg, e.screen.buffer[y][x].bg) for x in xs]
print('ruler:', cells(1, (8, 9, 10)), cells(6, (9,)))
e.send(alt('c'), 'down', *['right'] * 12); print('ruler+block:', cells(1, (9,)), cells(2, (9,)), cells(3, (9,))); e.send(alt('c'))
e.send('f10'); e.type('ruler 20\r'); print(e.status()[:30], cells(1, (9, 19)))
e.send('f10'); e.type('ruler off\r'); print(e.status()[:30], cells(1, (19,)))
e.send(alt('x')); print('exit', e.wait_exit())
e = Ed(['--ruler','x','--no-restore'], cwd=d); e.pump(0.4); print(e.line(0))
# Python strings: only the strings are colored as such, not the text between two of them. Each line is followed by a mask with "s"
# under the characters of strings.
python = [
    ('foo = "bar" + os.sep + "biz"',
     '      sssss            sssss'),
    ("x = 'for r' + os.sep + 'c'",
     "    sssssss            sss"),
    ('x = "a b" + os.sep + "c"',
     '    sssss            sss'),
    ('x = r"a" + os.sep + f\'b\' + Rb"c" + os.sep',
     '    ssss            ssss   sssss         '),
    ('x = "it\'s" + os.sep + \'say "q"\' + os.sep',
     '    ssssss            sssssssss         '),
    ('x = "a\\"b" + os.sep + ""',
     '    ssssss            ss'),
    ('x = """it\'s""" + os.sep + \'b\'',
     '    ssssssssss            sss'),
    ('r"""multi "a" + os.sep',
     'ssssssssssssssssssssss'),
    ('end""" + os.sep + "x"',
     'ssssss            sss')]
open(d+'/strings.py','w').write(''.join(text + '\n' for text, _ in python))
e = Ed(['--colors','256','--no-restore','strings.py'], cwd=d, cols=60, rows=14); e.pump(0.4)
string_color = e.screen.buffer[1][6].fg
for y, (text, mask) in enumerate(python, 1):
    row = e.screen.buffer[y]
    assert ''.join(row[x].data for x in range(len(text))) == text, e.line(y)
    colored = ''.join('s' if row[x].fg == string_color else ' ' for x in range(len(text)))
    assert colored == mask, (text, colored, mask)
e.close(); print('python strings: ok')
