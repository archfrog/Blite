from harness import *
import os, re, shutil
d='/tmp/t4'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
open(d+'/s.txt','w').write('Today, she sells sea shells by the sea shore.\nlookout cookin\nHi world, hi world\n')
e = Ed(['--no-backups','s.txt'], cwd=d)
e.send('f5'); e.type('s*e'); e.send('enter')
print(e.status(), e.cursor())
e.send('sf5'); print('again', e.cursor())
# translate with groups: {[lc]ook}{{out}|{in}} -> \1\0
e.send('cpgup','f6'); e.type('{[lc]ook}{{out}|{in}}'); e.send('enter'); e.type('\\1\\0'); e.send('enter')
e.type('g'); print(e.status())
print(e.line(2))
# \c cursor positioning & case-insensitive
e.send('cf5','cpgup','f5'); e.type('HI \\cworld'); e.send('enter'); print('cursor at', e.cursor(), e.status())
e.send('f6'); e.type('{[Hh]i} world'); e.send('enter'); e.type('\\0 there'); e.send('enter'); e.type('y'); e.type('n')
print(e.line(3), '|', e.status())
# BOL/EOL anchors and @
e.send('cf5','f6'); e.type('<{[a-z]+}'); e.send('enter'); e.type('[\\0]'); e.send('enter'); e.type('g')
e.show('after translations')
# column block: mark cols 0..3 on lines 1-3 and cut, then paste
e.send('cpgup',alt('c'),'down','down','right','right','right','kp-')
e.show('after column cut')
e.send('end','ins'); e.show('column paste at end of line 1')
e.send(alt('x')); print('exit prompt:', e.status()); e.type('n')
e.send(ctrl('x')); print('exited', e.wait_exit())
print(repr(open(d+'/s.txt').read()))
# an answer wider than the screen scrolls so that its end is seen, also with double-width characters
e = Ed(['--no-backups','s.txt'], cwd=d, cols=60, rows=10)
e.send('f5'); e.type('0123456789' * 6 + 'abc'); e.wait_status('abc'); print('long answer:', e.status(), e.cursor())
e.send(*['left'] * 3); print('cursor left:', e.status(), e.cursor())
e.type('中文字' * 9 + '.'); e.wait_status('.'); print('double width:', e.status(), e.cursor())
e.send('home'); print('its start:', e.status(), e.cursor())
e.send('esc'); e.close()
# and a very long one takes no time (it once took many seconds): copy the line, put it in the prompt
open(d+'/long.txt','w').write('x' * 200000 + '\n')
e = Ed(['--no-backups','long.txt'], cwd=d, cols=60, rows=10)
e.send('kp+'); e.wait_status('copied')
e.send('f5'); e.wait_status('Search for'); e.send('ins'); e.type('END')
e.wait_status('xxxEND', 10); print('very long answer:', e.status()[-10:], e.cursor())
e.close()

# An emptied question ends F5 and F6, as Esc does; Enter on the last pattern, which the question shows, uses it again; an empty
# replacement deletes the matches.
def message(): return re.sub(r'\s{3,}.*$', '', e.status().strip())
open(d+'/m.txt','w').write('one two\ntwo one\n')
e = Ed(['--no-backups', '--no-restore', 'm.txt'], cwd=d)
e.send('f5'); e.type('two'); e.send('enter'); print('found:', e.cursor())
e.send('f5'); print('shown again:', message()); e.send('enter'); print('Enter on it:', e.cursor())
e.send('f5', *['bksp'] * 3, 'enter'); print('emptied F5:', repr(message()), e.cursor())
e.send('f6', *['bksp'] * 3, 'enter'); print('emptied F6:', repr(message()), e.line(1), e.line(2))
e.send('home', 'cpgup', 'f6'); e.type('one '); e.send('enter'); print('replacement asked:', message()); e.send('enter', 'g')
print('empty replacement:', e.line(1), '|', e.line(2), '|', message()); e.close()

# Shift+F6 translates again, with the last pattern and replacement and without asking for them: forward from the cursor, or
# backward after Alt+F6. Ctrl+F6 turns regular expressions off and on: off, the pattern is the text itself (in BRIEF's patterns,
# ? is any character).
open(d + '/again.txt', 'w').write('a.c abc a.c\nabc a?c abc\n')
e = Ed(['--no-backups', '--no-restore', 'again.txt'], cwd=d)
e.send('f6'); e.type('a?c'); e.send('enter'); e.type('X'); e.send('enter'); e.type('y'); e.send('esc')
print('F6 once:', e.line(1), '|', e.line(2))
e.send('sf6'); print('Shift+F6 asks:', message()); e.type('y'); e.send('esc')
print('Shift+F6:', e.line(1), '|', e.line(2))
e.send('cf6'); print('Ctrl+F6:', message())
e.send('sf6'); e.type('g'); print('Shift+F6, regular expressions off:', e.line(1), '|', e.line(2))
e.send('cf6'); print('Ctrl+F6 again:', message())
e.send('cpgdn', 'af6'); e.type('abc'); e.send('enter'); e.type('Y'); e.send('enter'); e.type('y'); e.send('esc')
e.send('sf6'); e.type('y'); e.send('esc'); print('Alt+F6, then Shift+F6 backward:', e.line(1), '|', e.line(2))
e.close()

# \xHH in a pattern is the character HH (hexadecimal; one or two digits); \x without a digit is a bad pattern.
open(d + '/hex.txt', 'w').write('tab\there A+B\n')
e = Ed(['--no-backups', '--no-restore', 'hex.txt'], cwd=d)
for pattern in ('\\x41', '\\x2b', '\\x9', '\\x41\\x2BB', '\\xq'):
    e.send('cpgup', 'f5'); e.send(*['bksp'] * 20); e.type(pattern); e.send('enter')
    print('F5 %-12s' % pattern, e.cursor(), message())
e.close()
