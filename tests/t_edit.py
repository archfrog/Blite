from harness import *
import os, shutil
d='/tmp/t2'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
open(d+'/a.txt','w').write('alpha beta\n\tgamma\nlast\n')
e = Ed(['-b','a.txt'], cwd=d)
# virtual space typing on 'last' line
e.send('down','down','end','right','right','right'); e.type('Z')
assert e.line(3) == 'last   Z', repr(e.line(3))
# Alt-W write
e.send(alt('w')); assert 'Write successful' in e.status(), e.status()
assert open(d+'/a.txt').read() == 'alpha beta\n\tgamma\nlast   Z\n', repr(open(d+'/a.txt').read())
# undo restores
e.send(alt('u')); assert e.line(3) == 'last', repr(e.line(3))
e.send('kp*')  # undo again (nothing more maybe)
e.send(ctrl('u')); assert e.line(3) == 'last   Z', e.line(3)
# line mark + copy + paste
e.send(ctrl('pgup') if False else 'cpgup')
e.send(alt('l'),'down','kp+'); assert 'copied' in e.status(), e.status()
e.send('cpgdn','home','ins')
e.show('after line paste')
# overstrike
e.send('cpgup', alt('i')); e.type('XY'); assert e.line(1).startswith('XYpha'), e.line(1)
e.send(alt('i'))
# Alt-D delete line
e.send(alt('d')); assert e.line(1).strip()=='gamma', e.line(1)
# column mark
e.send('cpgup')
e.close()
print("ok basic")

# The kitty keyboard protocol's "disambiguate" level, as Alacritty sends it: the keypad's keys as CSI code u, Ctrl and Alt
# combinations as CSI code;modifiers u, Esc as CSI 27 u.
open(d+'/k.txt','w').write('one\ntwo\n')
e = Ed(['-b','k.txt'], cwd=d)
e.send('\x1b[57400u', '\x1b[57409u', '\x1b[57410u')  # keypad 1 . /
assert e.line(1) == '1./one', repr(e.line(1))
e.send('\x1b[57411u'); assert e.line(1) == 'one', repr(e.line(1))  # keypad * undoes the typing
e.send('\x1b[117;5u'); assert e.line(1) == '1./one', repr(e.line(1))  # Ctrl+U redoes
e.send('\x1b[57376u'); assert e.line(1) == '1./one', repr(e.line(1))  # F13: ignored, not typed
e.send('\x1b[57423u', '\x1b[57414u')  # keypad Home, Enter
assert e.line(1) == '' and e.line(2) == '1./one', (e.line(1), e.line(2))
e.send('\x1b[57419u', '\x1b[57420u', alt('l'), '\x1b[57413u')  # keypad Up, Down, Alt+L, keypad +
assert 'copied' in e.status() and 'Line: 2 ' in e.status(), e.status()
e.send(alt('l'), '\x1b[57412u'); assert e.line(2) == 'two', repr(e.line(2))  # keypad - cuts the line
e.send('\x1b[57425u'); assert e.line(2) == '1./one' and e.line(3) == 'two', (e.line(2), e.line(3))  # keypad Ins pastes
e.send('\x1b[100;3u'); assert e.line(2) == '1./one' and e.line(3) == '', (e.line(2), e.line(3))  # Alt+D deletes 'two'
e.send('\x1b[120;3u')  # Alt+X asks whether to save
assert 'save' in e.status().lower(), e.status()
e.send('\x1b[27u'); assert 'save' not in e.status().lower(), e.status()  # Esc cancels
e.close()
print("ok kitty keyboard protocol")

# The size of the marked block on the status line: characters for Alt+M and Alt+A (a line ending counts as one), lines for
# Alt+L, lines x columns for Alt+C.
open(d+'/m.txt','w').write('abcdef\nghijkl\nmnop\n')
def block_size(keys):
    e = Ed(['-b','m.txt'], cwd=d)
    e.send(*keys)
    status = e.status()
    e.close()
    return status
assert ' 1 char  ' in block_size(['right', alt('m')])
assert ' 4 chars  ' in block_size(['right', alt('m'), 'right', 'right', 'right'])
assert ' 3 chars  ' in block_size(['right', alt('a'), 'right', 'right', 'right'])
assert ' 6 chars  ' in block_size(['right', alt('a'), 'down', 'home'])
assert ' 5 chars  ' in block_size(['right', 'right', alt('m'), 'end'])
assert ' 1 line  ' in block_size([alt('l')])
assert ' 3 lines  ' in block_size([alt('l'), 'down', 'down'])
assert ' 2 x 3  ' in block_size([alt('c'), 'right', 'right', 'down'])
assert ' 3 x 1  ' in block_size(['down', 'down', alt('c'), 'up', 'up'])
assert 'Ovr  2 chars    UTF-8 LF  Line: 1 ' in block_size([alt('i'), alt('m'), 'right'])
status = block_size([alt('m'), 'right', alt('m')]); assert 'char' not in status, status
print("ok block size")
