from harness import *
import os, shutil
d='/tmp/t2'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
open(d+'/a.txt','w').write('alpha beta\n\tgamma\nlast\n')
e = Ed(['--no-backups','a.txt'], cwd=d)
# virtual space typing on 'last' line
e.send('down','down','end','right','right','right'); e.type('Z')
assert e.line(3) == 'last   Z', repr(e.line(3))
# Alt-W write
e.send(alt('w')); assert 'Write successful' in e.status(), e.status()
assert open(d+'/a.txt').read() == 'alpha beta\n\tgamma\nlast   Z\n', repr(open(d+'/a.txt').read())
# undo restores
e.send(alt('u')); assert e.line(3) == 'last', repr(e.line(3))
e.send('kp*')  # undo again: the last move to the right
e.send(ctrl('u'), ctrl('u')); assert e.line(3) == 'last   Z', e.line(3)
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
e = Ed(['--no-backups','k.txt'], cwd=d)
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
