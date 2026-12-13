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
