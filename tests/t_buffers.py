from harness import *
import os, re, shutil

# Deleting buffers, and read-only buffers.
d='/tmp/t8'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)

# Deleting buffers: one that is shown is replaced by the next in the buffer list (round to the first), the last one by an empty
# buffer without a file; a modified one is asked about, where the D of a held key is no answer.
for n in ('1', '2', '3', '4'):
    open(d+'/b'+n,'w').write('file '+n+'\n')
def buffers():
    """The names in the open buffer list."""
    return [m.group(1) for line in e.screen.display for m in [re.search(r'\d\) [ *] (\[No file\]|\S+) ', line)] if m]
def title_of(row=0): return e.screen.display[row].strip('═─ ')
e = Ed(['--no-backups','b1','b2','b3','b4'], cwd=d)
e.send(alt('n'), alt('n'), alt('b')); assert buffers() == ['b3', 'b1', 'b2', 'b4'], buffers()  # the current one first
e.send(alt('d')); assert buffers() == ['b1', 'b2', 'b4'], buffers()  # the shown one: the next row is shown
e.send('end', 'del'); assert buffers() == ['b1', 'b2'], buffers()  # the last row, not shown; Del as Alt+D
e.send('home', alt('d'), alt('d'), '-', '-'); assert buffers() == ['[No file]'], buffers()  # a held key; Minus as Alt+D
e.send('esc'); assert title_of() == '' and e.line(1) == '', (title_of(), e.line(1))
e.send('cminus'); assert 'No buffer to delete' in e.status(), e.status()
e.type('x'); assert title_of() == '*' and e.line(1) == 'x', title_of()  # the empty buffer is usable
e.send('cminus', 'n'); assert e.line(1) == 'x', e.line(1)
e.send('cminus', 'y'); assert title_of() == '' and e.line(1) == '', title_of()
e.close()
e = Ed(['--no-backups','b1','b2','b3'], cwd=d)
e.type('changed '); e.send(alt('b'), alt('d'), alt('d'), alt('d'))  # modified: asked about, however long Alt+D is held
assert 'has not been saved' in e.status(), e.status()
e.send('n'); assert buffers() == ['b1', 'b2', 'b3'], buffers()
e.send(alt('d'), 'y'); assert buffers() == ['b2', 'b3'], buffers()
e.send('esc'); assert title_of() == d+'/b2', title_of()
e.send(alt('n'), 'cminus'); assert title_of() == d+'/b2', title_of()  # Ctrl+Minus: round to the first
e.send('cminus'); assert title_of() == '' and 'Buffer deleted' in e.status(), (title_of(), e.status())  # the last one
e.close()
assert open(d+'/b1').read() == 'file 1\n'
e = Ed(['--no-backups','b1','b2','b3'], cwd=d)  # two windows: deleting the other window's buffer leaves the current one alone
e.send('f3', 'down', alt('n'))
rows = [i for i, line in enumerate(e.screen.display) if '═══' in line or '───' in line]
assert [title_of(i) for i in rows] == [d+'/b1', d+'/b2'], [title_of(i) for i in rows]
e.send(alt('b')); assert buffers() == ['b2', 'b1', 'b3'], buffers()
e.send('down', alt('d'), 'esc')
assert [title_of(i) for i in rows] == [d+'/b3', d+'/b2'], [title_of(i) for i in rows]
e.send(alt('b'), alt('d'), alt('d'), alt('d'), 'esc')  # both windows end up with the empty buffer
assert [title_of(i) for i in rows] == ['', ''], [title_of(i) for i in rows]
e.send(alt('x')); assert e.wait_exit()
# Letters select the next buffer whose name starts with them, ignoring case; they no longer run the commands.
for name in ('apple.txt', 'avocado.txt', 'Banana.txt', 'deleted.txt'):
    open(d+'/'+name, 'w').write(name + '\n')
def selected():
    """The name on the row whose background differs from the others': the selection."""
    rows = [(m.group(1), e.screen.buffer[y][m.start(1)].bg) for y, line in enumerate(e.screen.display)
            for m in [re.search(r'\d\) [ *] (\S+) ', line)] if m]
    return [name for name, bg in rows if [b for _, b in rows].count(bg) == 1]
e = Ed(['--no-backups', 'apple.txt', 'avocado.txt', 'Banana.txt', 'deleted.txt'], cwd=d); e.send(alt('b'))
e.type('b'); print('b:', selected()); e.type('a'); print('a:', selected()); e.type('a'); print('a again:', selected())
e.type('d'); print('d:', selected(), buffers()); e.type('w'); print('w, no match:', selected())
e.send('enter'); assert title_of() == d+'/deleted.txt', title_of()
e.send(alt('b')); e.type('A'); e.send(alt('e')); assert title_of() == d+'/apple.txt', title_of()
e.close()
print("ok deleting buffers")

# Read-only buffers: no command changes the text, the modified flag or the file; moving, marking, copying and searching work.
text = 'alpha beta\n\tgamma delta\nepsilon\n'
open(d+'/ro.txt','w').write(text); open(d+'/rw.txt','w').write('other\n')
e = Ed(['--no-backups','--readonly','ro.txt','new.txt'], cwd=d)
def field(): return re.search(r' (RO|RW)\b', e.screen.display[-1]).group(1)
def unchanged(what):
    assert [e.line(i) for i in (1, 2, 3)] == ['alpha beta', '        gamma delta', 'epsilon'], (what, e.screen.display[1:5])
    assert title_of() == d+'/ro.txt', (what, title_of())
assert field() == 'RO', e.screen.display[-1]
e.send('kp+')  # copying is allowed, and fills the scrap for the paste below
for what, keys in {'typing': ['x'], 'enter': ['enter'], 'split': [ctrl('m')], 'tab': ['tab'], 'backspace': ['right', 'bksp'],
                   'delete': ['del'], 'line': [alt('d')], 'to end': [alt('k')], 'to start': [ctrl('k')], 'word': [K['abksp']],
                   'quote': [alt('q')], 'paste': ['ins'], 'cut': ['kp-'],
                   'pasted text': ['\x1b[200~pasted\x1b[201~'], 'translate': [alt('t')], 'read file': [alt('r')],
                   'save': [alt('w')]}.items():
    e.send('cpgup'); e.send(*keys)
    assert 'Buffer is read-only.' in e.screen.display[-1], (what, e.screen.display[-1]); unchanged(what)
for what, keys in {'block delete': ['del'], 'block cut': ['kp-'], 'indent': ['tab'], 'outdent': ['stab']}.items():
    e.send('cpgup', alt('l'), 'down', *keys)
    assert 'Buffer is read-only.' in e.screen.display[-1], (what, e.screen.display[-1]); unchanged(what)
    e.send(alt('l'))
for command in ('toupper', 'line_ending crlf', 'crlf on'):
    e.send('cpgup', 'f10'); e.type(command + '\r')
    assert 'Buffer is read-only.' in e.screen.display[-1] and '  LF  ' in e.screen.display[-1], (command, e.screen.display[-1])
    unchanged(command)
e.send('cpgup', 'f5'); e.type('gamma\r'); assert e.cursor()[0] == 2, e.cursor()  # searching works
e.send(alt('n')); assert field() == 'RW', e.screen.display[-1]  # a file that does not exist yet is to be written
e.send(alt('n'), 'cpgup', 'f10'); e.type('read_only off\r'); assert field() == 'RW', e.screen.display[-1]
e.type('x'); assert e.line(1) == 'xalpha beta', e.line(1)
e.send('f10'); e.type('read_only on\r'); assert field() == 'RW' and 'Save the buffer' in e.status(), e.status()
e.send(alt('w'), 'f10'); e.type('read_only\r'); assert field() == 'RO', e.screen.display[-1]
e.close()
assert open(d+'/ro.txt').read() == 'x' + text
os.chmod(d+'/ro.txt', 0o444)
e = Ed(['--no-backups','ro.txt','rw.txt'], cwd=d); assert field() == 'RO', e.screen.display[-1]  # the file itself
e.send(alt('n')); assert field() == 'RW', e.screen.display[-1]
e.close(); os.chmod(d+'/ro.txt', 0o644)
# Alt+O gives a read-only buffer a file of its own, which it may change and save; the read-only file stays as it was. The same
# for a file that is read-only on disk.
for how, args in (('-r', ['-r']), ('on disk', [])):
    copy = d + '/copy.txt'
    if os.path.exists(copy): os.remove(copy)
    if not args: os.chmod(d+'/ro.txt', 0o444)
    e = Ed(['--no-backups', '--no-restore'] + args + ['ro.txt'], cwd=d); before = open(d+'/ro.txt').read()
    e.send(alt('o'), *['bksp'] * 6); e.type('copy.txt'); e.send('enter')
    message = re.sub(r'\s{3,}.*$', '', e.status().strip())
    print('Alt+O, read-only ' + how + ':', message, '|', field(), '|', title_of().replace(d, 'D'))
    e.type('new '); e.send(alt('w')); e.wait_status('Write successful'); e.close(); os.chmod(d+'/ro.txt', 0o644)
    print('  copy.txt:', repr(open(copy).read()[:15]), '| ro.txt unchanged:', open(d+'/ro.txt').read() == before)
print("ok read-only buffers")

# Alt+O: a new name changes the output file; the name the question shows, left as it is, ends the command without a message.
def message(): return re.sub(r'\s{3,}.*$', '', e.status().strip())
open(d + '/o.txt', 'w').write('text\n'); open(d + '/taken.txt', 'w').write('x\n')
e = Ed(['--no-backups', '--no-restore', 'o.txt'], cwd=d)
e.send(alt('o')); print('Alt+O asks:', message()); e.send('enter'); print('unchanged name:', repr(message()), title_of())
e.send(alt('o'), *['bksp'] * 5); e.type('taken.txt'); e.send('enter'); print('a file that exists:', message())
e.send(alt('o'), *['bksp'] * 5); e.type('new.txt'); e.send('enter'); print('new name:', message(), title_of()); e.close()

# A file in the home folder is shown with "~" for it: in the window title, the buffer list and Alt+F; others with their full path.
home = d + '/home'; os.makedirs(home + '/notes', exist_ok=True)
open(home + '/notes/todo.txt', 'w').write('todo\n'); open(d + '/outside.txt', 'w').write('out\n')
e = Ed(['--no-backups', '--no-restore', 'home/notes/todo.txt', 'outside.txt'], cwd=d, env={'HOME': home}, cols=80, rows=10)
print('title in the home folder:', title_of(), '| outside:', end=' '); e.send(alt('n')); print(title_of().replace(d, 'D'))
e.send(alt('b')); print('buffer list:', [l.strip(' ║').replace(d, 'D') for l in e.screen.display if ') ' in l]); e.send('esc')
e.send(alt('n'), alt('f')); print('Alt+F:', re.sub(r'\s{3,}.*$', '', e.status().strip())[:30])
e.send('x'); print('modified:', title_of()); e.close()
