from harness import *
import os, shutil
d='/tmp/t5'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
open(d+'/u.txt','wb').write('æøå line one\r\n    indented: 日本\r\nthird\r\n'.encode())
open(d+'/l1.txt','wb').write(b'caf\xe9 latin1\n')
e = Ed(['-b','u.txt','l1.txt'], cwd=d)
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
